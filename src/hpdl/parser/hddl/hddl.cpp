/**
 * @file hddl.cpp
 * @brief Frontend HDDL -> Domain/Problem (ver hddl.hh).
 *
 * Este fichero es la capa de "compilacion" del frontend: recorre el arbol de
 * expresiones S y construye los objetos internos del planificador llamando a la
 * misma API que usa la gramatica HPDL (Domain::addTask, addLiteral, TermTable,
 * CompoundTask/Method/TaskNetwork...). No hay texto intermedio ni reparseo.
 */

#include "hpdl/parser/hddl/hddl.hh"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "hpdl/common/constants.hh"
#include "hpdl/common/constantsymbol.hh"
#include "hpdl/common/termTable.hh"
#include "hpdl/common/type.hh"
#include "hpdl/common/variablesymbol.hh"
#include "hpdl/htn/task.hh"
#include "hpdl/common/meta.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/htn/compoundtask.hh"
#include "hpdl/htn/method.hh"
#include "hpdl/htn/primitivetask.hh"
#include "hpdl/htn/taskheader.hh"
#include "hpdl/htn/tasknetwork.hh"
#include "hpdl/lang/effects/andEffect.hh"
#include "hpdl/lang/effects/literaleffect.hh"
#include "hpdl/lang/effects/foralleffect.hh"
#include "hpdl/lang/fluentConstant.hh"
#include "hpdl/lang/fluentNumber.hh"
#include "hpdl/lang/fluentVar.hh"
#include "hpdl/lang/goals/andGoal.hh"
#include "hpdl/lang/goals/comparationGoal.hh"
#include "hpdl/lang/goals/cutgoal.hh"
#include "hpdl/lang/goals/existsgoal.hh"
#include "hpdl/lang/goals/forallgoal.hh"
#include "hpdl/lang/goals/implyGoal.hh"
#include "hpdl/lang/goals/literalgoal.hh"
#include "hpdl/lang/goals/orGoal.hh"
#include "hpdl/parser/hddl/sexp.hh"
#include "hpdl/engine/engine.hh"
#include "hpdl/parser/papi.hh"

using namespace std;
using namespace sexp;


namespace hddl {

// ---------------------------------------------------------------------------
// Diagnostico
// ---------------------------------------------------------------------------

Diagnostics::Diagnostics(ostream * o) : out(o), errors(0), warnings(0) {}

void Diagnostics::error(const std::string & msg) {
    errors++;
    if (out)
        *out << file << ": error: " << msg << endl;
}

void Diagnostics::warning(const std::string & msg) {
    warnings++;
    if (out)
        *out << file << ": warning: " << msg << endl;
}

// ---------------------------------------------------------------------------
// Utilidades del arbol
// ---------------------------------------------------------------------------

namespace {

bool isKeyword(const Node & n) {
    return !n.list && !n.atom.empty() && n.atom[0] == ':';
}

const Node * findSection(const vector<Node> & body, const string & kw) {
    for (size_t i = 0; i < body.size(); i++)
        if (body[i].list && head(body[i]) == kw)
            return &body[i];
    return 0;
}

vector<const Node *> findSections(const vector<Node> & body, const string & kw) {
    vector<const Node *> r;
    for (size_t i = 0; i < body.size(); i++)
        if (body[i].list && head(body[i]) == kw)
            r.push_back(&body[i]);
    return r;
}

/// Extrae los pares "clave :valor" de una seccion (metodo, :htn...).
map<string, Node> fieldsOf(const Node & sec, size_t from) {
    map<string, Node> f;
    for (size_t i = from; i + 1 < sec.kids.size(); i++) {
        if (isKeyword(sec.kids[i]))
            f[sec.kids[i].atom] = sec.kids[i + 1];
    }
    return f;
}

struct TypedItem {
    string name;
    string type;
    TypedItem(const string & n, const string & t) : name(n), type(t) {}
};

/// Lista tipada PDDL: `?x ?y - tipo ?z - otro`.
vector<TypedItem> typedPairs(const vector<Node> & items, size_t from) {
    vector<TypedItem> out;
    vector<string> pending;
    for (size_t i = from; i < items.size(); i++) {
        const Node & e = items[i];
        if (!e.list && e.atom == "-") {
            if (i + 1 < items.size()) {
                const Node & t = items[i + 1];
                string tn = t.list ? (t.kids.size() > 1 ? sexp::dump(t.kids[1]) : "object")
                                   : t.atom;
                for (size_t k = 0; k < pending.size(); k++)
                    out.push_back(TypedItem(pending[k], tn));
                pending.clear();
                i++;
            }
            continue;
        }
        if (!e.list)
            pending.push_back(e.atom);
    }
    for (size_t k = 0; k < pending.size(); k++)
        out.push_back(TypedItem(pending[k], ""));
    return out;
}

bool isVariableName(const string & s) {
    return !s.empty() && s[0] == '?';
}

bool isNumber(const Node & n) {
    if (n.list || n.atom.empty())
        return false;
    size_t i = 0;
    if (n.atom[i] == '+' || n.atom[i] == '-')
        i++;
    if (i >= n.atom.size())
        return false;
    bool dot = false;
    for (; i < n.atom.size(); i++) {
        if (n.atom[i] == '.' && !dot) {
            dot = true;
            continue;
        }
        if (!isdigit((unsigned char) n.atom[i]))
            return false;
    }
    return true;
}

/// Nombre valido en HPDL para un tipo (los guiones no valen como identificador).
string sanitize(const string & t) {
    string r(t);
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] == '-')
            r[i] = '_';
    return r;
}

/// Copia del arbol sustituyendo atomos segun `m`.
Node renameNode(const Node & n, const map<string, string> & m) {
    if (!n.list) {
        map<string, string>::const_iterator it = m.find(n.atom);
        return it == m.end() ? n : sexp::atom(it->second);
    }
    Node r = sexp::list();
    for (size_t i = 0; i < n.kids.size(); i++)
        r.kids.push_back(renameNode(n.kids[i], m));
    return r;
}

} // namespace

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

namespace {

class Builder {
public:
    Engine * engine;
    Domain * dom;
    Problem * prob;
    TermTable * tt;
    Diagnostics * diag;
    int fileid;
    /// id del predicado `same` si se ha sintetizado
    int sameId;
    /// id de la accion `noop-empty` si algun metodo no tiene subtareas
    int noopId;
    /// tipos para los que se ha declarado `type_member_<tipo>`
    vector<string> typeMemberTypes;
    /// jerarquia de tipos (tipo -> supertipo) para los hechos del problema
    map<string, string> typeParents;
    /// constantes del dominio con su tipo (para las guardas del problema)
    vector<pair<string, string> > constTypes;
    /// arbol de la precondicion de cada accion (para compilar :goal)
    map<int, Node> actPre;
    /// cache literal -> tarea `__goal_*` ya creada
    map<string, int> achieverCache;
    /// nombre de cada tarea `__goal_*` (el TaskHeader lo necesita como meta)
    map<int, string> achieverName;

    Builder(Engine * e, Domain * d, Problem * p, Diagnostics * g, int fid)
        : engine(e), dom(d), prob(p), diag(g), fileid(fid), sameId(-1), noopId(-1) {
        tt = e->getTermTable();
    }

    // --- simbolos ---------------------------------------------------------
    int newMeta(const string & name) {
        int mid = (int) dom->metainfo.size();
        dom->metainfo.push_back(new Meta(name.c_str(), 0, fileid));
        return mid;
    }

    /// Meta de una cabecera de tarea (necesita `candidates` para la resolucion).
    int newMetaTH(const string & name) {
        int mid = (int) dom->metainfo.size();
        dom->metainfo.push_back(new MetaTH(name.c_str(), 0, fileid));
        return mid;
    }

    /// Identificador del nombre (compartido por predicados, acciones y tareas).
    int nameId(const string & name) {
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
        if (it != dom->ldictionary.end())
            return it->second;
        int id = engine->takeId();
        dom->ldictionary.insert(make_pair(name, id));
        return id;
    }

    /// Crea una variable nueva y devuelve su clave de termino.
    pkey makeVar(const string & name) {
        int mid = (int) dom->metainfo.size();
        VariableSymbol * v = new VariableSymbol(engine, -1, mid);
        pkey k = tt->addVariable(v);
        dom->metainfo.push_back(new Meta(name.c_str(), 0, fileid));
        return k;
    }

    void setTypes(const pkey & k, const vector<Type *> & types) {
        if (types.empty())
            return;
        tt->getVariable(k)->addTypes2((vector<Type *> *) &types);
    }

    Type * type(const string & name) {
        const Type * t = dom->addType(name.c_str());
        return dom->getModificableType(t->getId());
    }

    /// Constante del problema/dominio (se registra una sola vez).
    pkey constant(const string & name) {
        ConstantSymbol * existing = tt->getConstantFromName(name.c_str());
        if (existing)
            return make_pair(existing->getId(), 0);
        ConstantSymbol * c = new ConstantSymbol(engine, name.c_str());
        pkey k = tt->addConstant(c);
        c->setFileId(fileid);
        return k;
    }

    /**
     * Tipos que declara el predicado `id` en la posicion `pos` (vacio si el
     * predicado no existe o no declara tipo ahi).
     */
    vector<Type *> predicateTypes(int id, int pos) {
        vector<Type *> r;
        LiteralTableRange range = dom->getLiteralRange(id);
        for (literaltablecit it = range.first; it != range.second; ++it) {
            Literal * p = it->second;
            if (pos >= p->sizep())
                continue;
            pkey k = p->getParameter(pos);
            if (!tt->isVariable(k))
                continue;
            vctype * types = tt->getVariable(k)->getTypes();
            for (size_t i = 0; i < types->size(); i++)
                if (find(r.begin(), r.end(), (*types)[i]) == r.end())
                    r.push_back((*types)[i]);
        }
        return r;
    }

    // --- ambito de variables ---------------------------------------------
    struct Scope {
        map<string, pkey> vars;

        bool find(const string & name, pkey * out) const {
            map<string, pkey>::const_iterator it = vars.find(name);
            if (it == vars.end())
                return false;
            *out = it->second;
            return true;
        }
    };

    pkey term(const Node & n, Scope * sc, bool * ok) {
        *ok = true;
        if (n.list) {
            diag->error("se esperaba un termino simple: " + sexp::dump(n));
            *ok = false;
            return make_pair(-2, 0);
        }
        if (isVariableName(n.atom)) {
            pkey k;
            if (sc->find(n.atom, &k))
                return k;
            k = makeVar(n.atom);
            sc->vars[n.atom] = k;
            return k;
        }
        return constant(n.atom);
    }

    // --- goals ------------------------------------------------------------
    Goal * goal(const Node & n, Scope * sc);

    Goal * literalGoal(const Node & n, Scope * sc, bool polarity) {
        if (n.kids.empty())
            return 0;
        string name = n.kids[0].atom;
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
        if (it == dom->ldictionary.end()) {
            diag->error("predicado no declarado: `" + name + "'");
            return 0;
        }
        LiteralGoal * lit = new LiteralGoal(engine, it->second, newMeta(name));
        lit->setPolarity(polarity);
        for (size_t i = 1; i < n.kids.size(); i++) {
            bool ok = true;
            pkey k = term(n.kids[i], sc, &ok);
            if (!ok)
                return 0;
            if (tt->isVariable(k))
                setTypes(k, predicateTypes(it->second, (int) i - 1));
            lit->addParameter(k);
        }
        return lit;
    }

    Node rewriteEquality(const Node & n) {
        // (= ?a ?b) entre objetos -> (same ?a ?b); con numeros se deja igual
        if (!n.list)
            return n;
        Node r = sexp::list();
        for (size_t i = 0; i < n.kids.size(); i++)
            r.kids.push_back(rewriteEquality(n.kids[i]));
        if (head(r) == "=" && r.kids.size() == 3 && !isNumber(r.kids[1]) &&
            !isNumber(r.kids[2]) && !r.kids[1].list && !r.kids[2].list) {
            r.kids[0] = sexp::atom("same");
        }
        return r;
    }

    Evaluable * evaluable(const Node & n, Scope * sc) {
        if (isNumber(n))
            return new FluentNumber(engine, atof(n.atom.c_str()));
        bool ok = true;
        pkey k = term(n, sc, &ok);
        if (!ok)
            return 0;
        if (tt->isVariable(k))
            return new FluentVar(engine, &k);
        return new FluentConstant(engine, k);
    }

    Goal * comparation(const Node & n, Scope * sc) {
        Comparator cmp = CEQUAL;
        if (head(n) == ">")
            cmp = CGREATHER;
        else if (head(n) == "<")
            cmp = CLESS;
        else if (head(n) == ">=")
            cmp = CGREATHER_EQUAL;
        else if (head(n) == "<=")
            cmp = CLESS_EQUAL;
        else if (head(n) == "!=" || head(n) == "<>")
            cmp = CDISTINCT;
        if (n.kids.size() != 3)
            return 0;
        Evaluable * a = evaluable(n.kids[1], sc);
        Evaluable * b = evaluable(n.kids[2], sc);
        if (!a || !b) {
            delete a;
            delete b;
            return 0;
        }
        ComparationGoal * cg = new ComparationGoal(engine);
        cg->setComparator(cmp);
        cg->setFirst(a);
        cg->setSecond(b);
        return cg;
    }

    /**
     * Una variable de la red de tareas que no aparece en la precondicion del
     * metodo quedaria libre al expandir (el motor no renombra las locales), y
     * al aplicar el efecto abortaria. Se ligan con guardas de tipo, igual que
     * hace pandaPIparser.
     */
    void addTypeGuards(Goal ** pre, TaskNetwork * tn, const vector<pkey> & locals,
                       const set<int> & skip) {
        vector<Goal *> guards;
        set<int> done;
        // 1) parametros propios del metodo: uno a uno, como pandaPIparser
        for (size_t i = 0; i < locals.size(); i++) {
            if (!tt->isVariable(locals[i]) || done.count(locals[i].first))
                continue;
            done.insert(locals[i].first);
            vctype * types = tt->getVariable(locals[i])->getTypes();
            if (types->empty())
                continue;
            string tname = (*types)[0]->getName();
            if (sexp::lower(tname) == "object")
                continue;
            int id = typeMemberId(tname);
            LiteralGoal * g = new LiteralGoal(engine, id, newMeta("type_member_" + sanitize(tname)));
            g->addParameter(locals[i]);
            guards.push_back(g);
        }
        // 2) variables que solo aparecen en la red de tareas
        for (int i = 0; i < tn->getNumOfNodes(); i++) {
            const Task * t = tn->getTask(i);
            for (keylistcit k = t->parametersBegin(); k != t->parametersEnd(); k++) {
                if (!tt->isVariable(*k))
                    continue;
                VariableSymbol * v = tt->getVariable(*k);
                if (done.count(k->first) || skip.count(k->first))
                    continue;
                vctype * types = v->getTypes();
                if (types->empty())
                    continue;
                done.insert(k->first);
                string tname = (*types)[0]->getName();
                if (sexp::lower(tname) == "object")
                    continue;
                int id = typeMemberId(tname);
                LiteralGoal * g = new LiteralGoal(engine, id, newMeta("type_member_" + sanitize(tname)));
                g->addParameter(*k);
                guards.push_back(g);
            }
        }
        if (guards.empty())
            return;
        // las guardas van primero: es el orden que usa pandaPIparser y el que
        // aprovecha mejor la restriccion de tipos al unificar
        AndGoal * ag = new AndGoal(engine);
        for (size_t i = 0; i < guards.size(); i++)
            ag->addGoalByRef(guards[i]);
        if (*pre) {
            if ((*pre)->isAndGoal()) {
                AndGoal * old = (AndGoal *) *pre;
                goalcit it = old->getBegin();
                for (; it != old->getEnd(); it++)
                    ag->addGoalByRef((Goal *) *it);
            }
            else {
                ag->addGoalByRef(*pre);
            }
        }
        *pre = ag;
    }
    // --- compilacion del :goal a red de tareas ----------------------------
    /**
     * Aplana un `(and ...)` en literales.
     */
    void flattenLiterals(const Node & n, vector<Node> * out) {
        if (!n.list || n.kids.empty())
            return;
        string h = head(n);
        if (h == "and") {
            for (size_t i = 1; i < n.kids.size(); i++)
                flattenLiterals(n.kids[i], out);
            return;
        }
        out->push_back(n);
    }

    /// Recorre un efecto recogiendo sus literales.
    /// (dynamic_cast: los `isAndEffect()` de las subclases no son const y en un
    /// puntero const se llamaria a la version base, que devuelve false.)
    void collectLiteralEffects(const Effect * e, vector<const LiteralEffect *> * out) {
        if (!e)
            return;
        if (const AndEffect * ae = dynamic_cast<const AndEffect *>(e)) {
            for (effectcit i = ae->getBegin(); i != ae->getEnd(); i++)
                collectLiteralEffects(*i, out);
            return;
        }
        if (const LiteralEffect * le = dynamic_cast<const LiteralEffect *>(e)) {
            out->push_back(le);
            return;
        }
        if (dynamic_cast<const ForallEffect *>(e))
            diag->warning("efecto :forall no soportado al compilar el :goal");
    }

    /// ¿Es un literal positivo atomico? (lo que se puede "lograr")
    bool isPositiveAtom(const Node & n) {
        if (!n.list || n.kids.empty() || n.kids[0].list)
            return false;
        string h = head(n);
        return h != "not" && h != "and" && h != "or" && h != "forall" && h != "exists" &&
               h != "imply" && h != "=" && h != "same";
    }

    /// Clave canonica de un literal (para el cache y la deteccion de ciclos).
    string literalKey(const Node & n) { return sexp::lower(sexp::dump(n)); }

    /**
     * Compila un objetivo PDDL a una red de tareas mediante regresion:
     *
     *   __goal_<k>_<pred>   se cumple con un metodo por accion que lo produce;
     *                       ese metodo exige como subtareas las precondiciones
     *                       positivas de la accion (que a su vez son
     *                       `__goal_*`, recursivamente) y despues la accion.
     *
     * Ademas cada tarea tiene un metodo `already` (precondicion = el propio
     * literal, sin subtareas) para el caso de que ya se cumpla.
     *
     * Los literales negativos de una precondicion no se pueden "lograr": se
     * dejan como condicion del metodo. `chain` evita ciclos; `depth` acota la
     * recursion (si se pasa, la precondicion se deja como condicion normal).
     */
    int achieverFor(const Node & lit, set<string> * chain, int depth) {
        if (!isPositiveAtom(lit) || depth > 6)
            return -1;
        string key = literalKey(lit);
        map<string, int>::const_iterator cached = achieverCache.find(key);
        if (cached != achieverCache.end())
            return cached->second;
        if (chain->count(key))
            return -1; // ciclo: no se genera achiever para este literal

        const Node & headNode = lit;
        string pname = headNode.kids[0].atom;
        ldictionaryit pit = SearchDictionary(&dom->ldictionary, pname.c_str());
        if (pit == dom->ldictionary.end())
            return -1;
        int pid = pit->second;

        vector<pkey> gargs;
        for (size_t a = 1; a < headNode.kids.size(); a++) {
            if (headNode.kids[a].list)
                return -1;
            // un subobjetivo con variables libres (p.ej. `(on ?x b)` sacado de
            // la precondicion de otra accion) no es un objetivo concreto: se
            // deja como condicion y lo ligan las guardas de tipo
            if (isVariableName(headNode.kids[a].atom))
                return -1;
            gargs.push_back(constant(headNode.kids[a].atom));
        }

        ostringstream tn;
        tn << "__goal_" << achieverCache.size() << "_" << pname;
        string tname = tn.str();
        int tid = nameId(tname);
        CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
        // se marca antes de bajar para cortar la recursion
        achieverCache[key] = tid;
        achieverName[tid] = tname;

        chain->insert(key);

        // --- metodo "ya se cumple" ----------------------------------------
        {
            Scope sc;
            Goal * pre = goal(headNode, &sc);
            Method * m = new Method(engine, newMeta("m_already_" + tname), ct);
            m->setPrecondition(pre);
            TaskNetwork * tn2 = new TaskNetwork(engine);
            TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
            tn2->addTask(th);
            tn2->fixTaskNetwork();
            m->setTaskNetwork(tn2);
            ct->addMethod(m);
        }

        // --- un metodo por accion que produce el literal -------------------
        tasktablecit it, e = dom->getEndTask();
        for (it = dom->getBeginTask(); it != e; ++it) {
            Task * t = (*it).second;
            if (!t->isPrimitiveTask() || t->getId() == noopId)
                continue;
            PrimitiveTask * act = (PrimitiveTask *) t;
            vector<const LiteralEffect *> leffs;
            collectLiteralEffects(act->getEffect(), &leffs);
            for (size_t m = 0; m < leffs.size(); m++) {
                const LiteralEffect * le = leffs[m];
                if (!le->getPol() || le->getId() != pid || le->sizep() != (int) gargs.size())
                    continue;

                // ligar parametros del efecto con los del objetivo
                Unifier u(engine);
                map<string, string> rename;
                bool compatible = true;
                for (size_t a = 0; a < gargs.size() && compatible; a++) {
                    pkey ep = le->getParameter((int) a);
                    if (tt->isVariable(ep)) {
                        u.addSubstitution(ep.first, gargs[a]);
                        if (tt->isConstant(gargs[a]))
                            rename[tt->getVariable(ep)->getName()] =
                                tt->getConstant(gargs[a])->getName();
                    }
                    else if (ep.first != gargs[a].first) {
                        compatible = false;
                    }
                }
                if (!compatible)
                    continue;

                // precondicion de la accion: positivos -> subtareas
                vector<int> subs;
                vector<Node> conds;
                map<int, Node>::const_iterator ap = actPre.find(act->getId());
                if (ap != actPre.end()) {
                    vector<Node> lits;
                    flattenLiterals(ap->second, &lits);
                    for (size_t l = 0; l < lits.size(); l++) {
                        Node ln = renameNode(lits[l], rename);
                        if (isPositiveAtom(ln)) {
                            int sub = achieverFor(ln, chain, depth + 1);
                            if (sub > 0)
                                subs.push_back(sub);
                            else
                                conds.push_back(ln);
                        }
                        else {
                            conds.push_back(ln);
                        }
                    }
                }

                ostringstream mn;
                mn << "m_" << tname << "_" << act->getName();
                Method * meth = new Method(engine, newMeta(mn.str()), ct);

                Goal * pre = 0;
                if (!conds.empty()) {
                    Node all = sexp::list();
                    all.kids.push_back(sexp::atom("and"));
                    for (size_t c = 0; c < conds.size(); c++)
                        all.kids.push_back(conds[c]);
                    Scope sc;
                    pre = goal(all, &sc);
                }

                TaskNetwork * tnw = new TaskNetwork(engine);
                vector<int> idx;
                for (size_t s = 0; s < subs.size(); s++) {
                    TaskHeader * sh = new TaskHeader(engine,
                        subs[s], newMetaTH(achieverName.count(subs[s])
                                               ? achieverName[subs[s]]
                                               : "subgoal"));
                    idx.push_back(tnw->addTask(sh));
                }
                TaskHeader * ah =
                    new TaskHeader(engine, act->getId(), newMetaTH(act->getName()));
                for (keylistcit p = act->parametersBegin(); p != act->parametersEnd(); p++)
                    ah->addParameter(*p);
                ah->varRenaming(&u, 0);
                int aidx = tnw->addTask(ah);
                idx.push_back(aidx);
                for (size_t s = 0; s + 1 < idx.size(); s++)
                    tnw->link(idx[s], aidx); // subobjetivos antes que la accion
                tnw->fixTaskNetwork();

                vector<pkey> noLocals;
                set<int> noSkip;
                addTypeGuards(&pre, tnw, noLocals, noSkip);

                meth->setPrecondition(pre);
                meth->setTaskNetwork(tnw);
                ct->addMethod(meth);
            }
        }
        chain->erase(key);

        dom->addTask(ct);
        return tid;
    }

    /// Compila el `:goal` completo a una red de tareas (paralela).
    TaskNetwork * compileGoal(const Node & goalNode) {
        vector<Node> lits;
        flattenLiterals(goalNode, &lits);
        if (lits.empty()) {
            diag->error("el :goal no contiene literales planificables");
            return 0;
        }
        TaskNetwork * net = new TaskNetwork(engine);
        vector<int> heads;
        set<string> chain;
        int skipped = 0;
        for (size_t i = 0; i < lits.size(); i++) {
            const Node & lit = lits[i];
            if (!isPositiveAtom(lit)) {
                diag->warning("parte del :goal no compilable a tareas, se omite: " +
                              sexp::dump(lit));
                skipped++;
                continue;
            }
            int tid = achieverFor(lit, &chain, 0);
            if (tid < 0) {
                diag->error("no se pudo compilar el objetivo " + sexp::dump(lit));
                skipped++;
                continue;
            }
            heads.push_back(net->addTask(
                new TaskHeader(engine, tid, newMetaTH(achieverName.count(tid) ? achieverName[tid]
                                                                     : "goal"))));
        }
        if (heads.empty()) {
            delete net;
            return 0;
        }
        net->fixTaskNetwork();
        return net;
    }

    void ensureSamePredicate() {
        if (SearchDictionary(&dom->ldictionary, "same") != dom->ldictionary.end())
            return;
        int id = nameId("same");
        LiteralEffect * p = new LiteralEffect(engine, id, newMeta("same"));
        pkey a = makeVar("?a"), b = makeVar("?b");
        p->addParameter(a);
        p->addParameter(b);
        dom->addLiteral(p);
        sameId = id;
    }

    /// true si el literal es el `same` sintetizado (o una comparacion de objetos).
    bool isSameLiteral(const Node & n) {
        return n.list && !n.kids.empty() && !n.kids[0].list && n.kids[0].atom == "same";
    }

    /**
     * Declara `(type_member_<tipo> ?v - object)` y devuelve su id.
     *
     * El motor liga las variables locales de un metodo solo a traves de su
     * precondicion (no las renombra al expandir), asi que una variable que no
     * aparezca en ningun literal quedaria libre y el efecto no se podria
     * aplicar. Estas guardas la ligan a las constantes de su tipo, que es lo
     * mismo que hace pandaPIparser al aplanar HDDL.
     */
    int typeMemberId(const string & type) {
        string name = "type_member_" + sanitize(type);
        if (SearchDictionary(&dom->ldictionary, name.c_str()) != dom->ldictionary.end())
            return SearchDictionary(&dom->ldictionary, name.c_str())->second;
        int id = nameId(name);
        LiteralEffect * p = new LiteralEffect(engine, id, newMeta(name));
        p->addParameter(makeVar("?v"));
        dom->addLiteral(p);
        typeMemberTypes.push_back(type);
        return id;
    }

    // --- efectos ----------------------------------------------------------
    /**
     * Construye un literal de efecto (o de estado inicial). Devuelve el tipo
     * concreto para no tener que convertir entre bases (`Effect` y `Literal`
     * son bases distintas de LiteralEffect y un C-cast entre ellas NO ajusta
     * el puntero: leeria memoria desplazada).
     */
    LiteralEffect * makeLiteral(const Node & lit, Scope * sc, bool polarity) {
        if (!lit.list || lit.kids.empty())
            return 0;
        string name = lit.kids[0].atom;
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
        if (it == dom->ldictionary.end()) {
            diag->error("predicado no declarado en un efecto: `" + name + "'");
            return 0;
        }
        LiteralEffect * le = new LiteralEffect(engine, it->second, newMeta(name));
        le->setPolarity(polarity);
        for (size_t i = 1; i < lit.kids.size(); i++) {
            bool ok = true;
            pkey k = term(lit.kids[i], sc, &ok);
            if (!ok)
                return 0;
            if (tt->isVariable(k))
                setTypes(k, predicateTypes(it->second, (int) i - 1));
            le->addParameter(k);
        }
        return le;
    }

    /// Literal de `:init` (o del predicado sintetizado `same`).
    Literal * initialLiteral(const Node & lit, Scope * sc) {
        Node n = lit;
        bool polarity = true;
        if (head(n) == "not" && n.kids.size() == 2) {
            polarity = false;
            n = n.kids[1];
        }
        return makeLiteral(n, sc, polarity);
    }

    Effect * effect(const Node & n, Scope * sc) {
        if (!n.list)
            return 0;
        string h = head(n);
        if (n.kids.empty())
            return 0;
        if (h == "and") {
            AndEffect * ae = new AndEffect(engine);
            for (size_t i = 1; i < n.kids.size(); i++) {
                Effect * e = effect(n.kids[i], sc);
                if (e)
                    ae->addEffectByRef(e);
            }
            return ae;
        }
        if (h == "when") {
            diag->warning("efecto condicional (:when) omitido: no soportado por el frontend HDDL");
            return 0;
        }
        bool polarity = true;
        const Node * lit = &n;
        Node tmp;
        if (h == "not" && n.kids.size() == 2) {
            polarity = false;
            tmp = n.kids[1];
            lit = &tmp;
        }
        return makeLiteral(*lit, sc, polarity);
    }

    // --- redes de tareas --------------------------------------------------
    struct Subtask {
        string id;
        string label;
        int name;
        vector<pkey> params;
    };

    /**
     * Recorre una lista de subtareas. `:subtasks (and (id (t ...)) ...)` o la
     * forma abreviada `(t ?x)`.
     */
    vector<Subtask> subtasks(const Node & section, Scope * sc) {
        vector<Node> body;
        for (size_t i = 0; i < section.kids.size(); i++)
            if (!isKeyword(section.kids[i]))
                body.push_back(section.kids[i]);
        if (!body.empty() && !body[0].list && body[0].atom == "and")
            body.erase(body.begin());
        else if (body.size() == 1 && body[0].list && head(body[0]) == "and")
            body.assign(body[0].kids.begin() + 1, body[0].kids.end());

        // forma abreviada: `:subtasks (tarea ?x ?y)`
        if (!body.empty() && !body[0].list) {
            Subtask st;
            st.label = body[0].atom;
            st.name = nameId(st.label);
            for (size_t k = 1; k < body.size(); k++) {
                bool ok = true;
                st.params.push_back(term(body[k], sc, &ok));
            }
            vector<Subtask> one;
            one.push_back(st);
            return one;
        }

        vector<Subtask> out;
        for (size_t i = 0; i < body.size(); i++) {
            const Node & item = body[i];
            if (!item.list || item.kids.empty())
                continue;
            const Node * atom = &item;
            Node inner;
            Subtask st;
            // (id (tarea ...)) frente a (tarea ...)
            if (item.kids.size() >= 2 && item.kids[1].list && !item.kids[0].list) {
                st.id = item.kids[0].atom;
                inner = item.kids[1];
                atom = &inner;
            }
            if (atom->kids.empty() || atom->kids[0].list)
                continue;
            st.label = atom->kids[0].atom;
            st.name = nameId(st.label);
            for (size_t k = 1; k < atom->kids.size(); k++) {
                bool ok = true;
                st.params.push_back(term(atom->kids[k], sc, &ok));
            }
            out.push_back(st);
        }
        return out;
    }

    vector<pair<string, string> > ordering(const Node * section) {
        vector<pair<string, string> > pairs;
        if (!section)
            return pairs;
        vector<Node> body;
        for (size_t i = 1; i < section->kids.size(); i++)
            if (!isKeyword(section->kids[i]))
                body.push_back(section->kids[i]);
        if (body.size() == 1 && body[0].list && head(body[0]) == "and")
            body.assign(body[0].kids.begin() + 1, body[0].kids.end());
        for (size_t i = 0; i < body.size(); i++) {
            const Node & it = body[i];
            if (!it.list)
                continue;
            if (head(it) == "<" && it.kids.size() >= 3)
                pairs.push_back(make_pair(sexp::dump(it.kids[1]), sexp::dump(it.kids[2])));
        }
        return pairs;
    }

    /// Accion vacia para metodos sin subtareas (el motor no expande una red vacia).
    int noopActionId() {
        if (noopId >= 0)
            return noopId;
        noopId = nameId("noop-empty");
        PrimitiveTask * t = new PrimitiveTask(engine, noopId, newMeta("noop-empty"));
        t->setPrecondition(0);
        t->setEffect(0);
        // inline: no debe aparecer en el plan (solo rellena redes vacias)
        t->setInline();
        dom->addTask(t);
        return noopId;
    }

    TaskNetwork * network(const map<string, Node> & fields, Scope * sc) {
        map<string, Node>::const_iterator it;
        bool ordered = false;
        it = fields.find(":ordered-subtasks");
        if (it == fields.end())
            it = fields.find(":ordered-tasks");
        if (it != fields.end())
            ordered = true;
        else {
            it = fields.find(":subtasks");
            if (it == fields.end())
                it = fields.find(":tasks");
        }
        if (it == fields.end())
            return new TaskNetwork(engine);

        vector<Node> one;
        Node section = sexp::list();
        section.kids.push_back(sexp::atom(":subtasks"));
        for (size_t i = 0; i < it->second.kids.size(); i++)
            section.kids.push_back(it->second.kids[i]);

        vector<Subtask> subs = subtasks(section, sc);

        if (subs.empty()) {
            // metodo sin subtareas: el motor no sabe expandir una red vacia
            TaskNetwork * tn = new TaskNetwork(engine);
            TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
            tn->addTask(th);
            tn->fixTaskNetwork();
            return tn;
        }

        TaskNetwork * tn = new TaskNetwork(engine);
        vector<int> index;
        for (size_t i = 0; i < subs.size(); i++) {
            TaskHeader * th = new TaskHeader(engine, subs[i].name, newMetaTH(subs[i].label));
            for (size_t k = 0; k < subs[i].params.size(); k++) {
                th->addParameter(subs[i].params[k]);
                if (tt->isVariable(subs[i].params[k]))
                    setTypes(subs[i].params[k], predicateTypes(subs[i].name, (int) k));
            }
            index.push_back(tn->addTask(th));
        }
        if (ordered) {
            for (size_t i = 0; i + 1 < index.size(); i++)
                tn->link(index[i], index[i + 1]);
        }
        else {
            map<string, Node>::const_iterator ord = fields.find(":ordering");
            vector<pair<string, string> > pairs =
                ordering(ord == fields.end() ? 0 : &ord->second);
            vector<string> ids;
            for (size_t i = 0; i < subs.size(); i++)
                ids.push_back(subs[i].id);
            for (size_t p = 0; p < pairs.size(); p++) {
                int a = -1, b = -1;
                for (size_t i = 0; i < ids.size(); i++) {
                    if (ids[i] == pairs[p].first)
                        a = index[i];
                    if (ids[i] == pairs[p].second)
                        b = index[i];
                }
                if (a > 0 && b > 0)
                    tn->link(a, b);
                else
                    diag->warning(":ordering hace referencia a una subtarea inexistente: (" +
                                  pairs[p].first + " < " + pairs[p].second + ")");
            }
        }
        tn->fixTaskNetwork();
        return tn;
    }

    // --- dominio ----------------------------------------------------------
    void buildTypes(const Node * sec, vector<string> * order,
                    map<string, string> * parents) {
        if (!sec)
            return;
        vector<TypedItem> tp = typedPairs(sec->kids, 1);
        for (size_t i = 0; i < tp.size(); i++) {
            if (sexp::lower(tp[i].name) == "object")
                continue;
            type(tp[i].name);
            (*order).push_back(tp[i].name);
            (*parents)[tp[i].name] = tp[i].type.empty() ? "object" : tp[i].type;
        }
        // supertipos citados sin declarar
        for (size_t i = 0; i < order->size(); i++) {
            string p = (*parents)[(*order)[i]];
            if (sexp::lower(p) == "object")
                continue;
            if (find(order->begin(), order->end(), p) == order->end()) {
                type(p);
                order->push_back(p);
                (*parents)[p] = "object";
            }
        }
        for (size_t i = 0; i < order->size(); i++) {
            Type * sub = dom->getModificableType((*order)[i].c_str());
            Type * sup = dom->getModificableType((*parents)[(*order)[i]].c_str());
            if (sub && sup && sub != sup)
                dom->setSuperType(sub, sup);
        }
        // tabla de herencia: la usan las unificaciones con tipos (isSubType)
        dom->buildTypeRelations();
        typeParents = *parents;
    }

    void buildPredicates(const Node * sec, vector<string> * order,
                         const map<string, string> & parents) {
        if (!sec)
            return;
        for (size_t i = 1; i < sec->kids.size(); i++) {
            const Node & p = sec->kids[i];
            if (!p.list || p.kids.empty())
                continue;
            string name = p.kids[0].atom;
            int id = nameId(name);
            LiteralEffect * lit = new LiteralEffect(engine, id, newMeta(name));
            Scope sc;
            vector<TypedItem> args = typedPairs(p.kids, 1);
            for (size_t k = 0; k < args.size(); k++) {
                pkey v = makeVar(args[k].name);
                if (!args[k].type.empty() && sexp::lower(args[k].type) != "object") {
                    vector<Type *> ts;
                    Type * t = dom->getModificableType(args[k].type.c_str());
                    if (!t)
                        t = const_cast<Type *>(dom->addType(args[k].type.c_str()));
                    if (t)
                        ts.push_back(t);
                    setTypes(v, ts);
                }
                lit->addParameter(v);
            }
            dom->addLiteral(lit);
        }
        (void) order;
        (void) parents;
    }

    /// Declaracion de tipos para constantes/objetos: registra las referencias
    /// inversas que usan forall/exists.
    void typeConstants(const vector<pkey> & keys, const vector<string> & types) {
        vector<ConstantSymbol *> syms;
        for (size_t i = 0; i < keys.size(); i++) {
            if (!tt->isConstant(keys[i]))
                continue;
            ConstantSymbol * c = tt->getConstant(keys[i]);
            syms.push_back(c);
            if (types.empty())
                continue;
            vector<Type *> ts;
            for (size_t k = 0; k < types.size(); k++) {
                Type * t = dom->getModificableType(types[k].c_str());
                if (t)
                    ts.push_back(t);
            }
            if (!ts.empty())
                c->addTypes2(&ts);
        }
        for (size_t k = 0; k < types.size(); k++) {
            Type * t = dom->getModificableType(types[k].c_str());
            if (t && !syms.empty())
                t->addRefsBy(&syms);
        }
    }

    void buildConstants(const Node * sec) {
        if (!sec)
            return;
        vector<TypedItem> items = typedPairs(sec->kids, 1);
        size_t i = 0;
        while (i < items.size()) {
            // agrupa los consecutivos que comparten tipo
            vector<string> names;
            string t = items[i].type;
            while (i < items.size() && items[i].type == t) {
                names.push_back(items[i].name);
                i++;
            }
            vector<pkey> keys;
            for (size_t k = 0; k < names.size(); k++) {
                keys.push_back(constant(names[k]));
                constTypes.push_back(make_pair(names[k], t));
            }
            vector<string> types;
            if (!t.empty() && sexp::lower(t) != "object")
                types.push_back(t);
            typeConstants(keys, types);
        }
    }

    void buildActions(const vector<Node> & body) {
        const char * keys[] = { ":action", 0 };
        for (int k = 0; keys[k]; k++) {
            vector<const Node *> acts = findSections(body, keys[k]);
            for (size_t a = 0; a < acts.size(); a++) {
                const Node & sec = *acts[a];
                string name = sec.kids.size() > 1 ? sec.kids[1].atom : "";
                map<string, Node> f = fieldsOf(sec, 2);
                int id = nameId(name);
                PrimitiveTask * task = new PrimitiveTask(engine, id, newMeta(name));
                Scope sc;
                map<string, Node>::const_iterator pit = f.find(":parameters");
                if (pit != f.end()) {
                    vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
                    for (size_t i = 0; i < ps.size(); i++) {
                        pkey v = makeVar(ps[i].name);
                        sc.vars[ps[i].name] = v;
                        if (!ps[i].type.empty() && sexp::lower(ps[i].type) != "object") {
                            vector<Type *> ts;
                            Type * t = dom->getModificableType(ps[i].type.c_str());
                            if (t)
                                ts.push_back(t);
                            setTypes(v, ts);
                        }
                        task->addParameter(v);
                    }
                }
                map<string, Node>::const_iterator g = f.find(":precondition");
                if (g != f.end()) {
                    actPre[id] = g->second;
                    task->setPrecondition(goal(g->second, &sc));
                }
                g = f.find(":effect");
                task->setEffect(g == f.end() ? 0 : effect(g->second, &sc));
                dom->addTask(task);
            }
        }
    }

    void buildTasks(const vector<Node> & body) {
        // 1) cabeceras y parametros
        map<string, CompoundTask *> tasks;
        vector<const Node *> decls = findSections(body, ":task");
        for (size_t i = 0; i < decls.size(); i++) {
            const Node & sec = *decls[i];
            string name = sec.kids.size() > 1 ? sec.kids[1].atom : "";
            if (tasks.count(name))
                continue;
            // una accion primitiva con el mismo nombre es un error de dominio
            CompoundTask * ct = new CompoundTask(engine, nameId(name), newMeta(name));
            map<string, Node> f = fieldsOf(sec, 2);
            map<string, Node>::const_iterator pit = f.find(":parameters");
            if (pit != f.end()) {
                vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
                for (size_t k = 0; k < ps.size(); k++) {
                    pkey v = makeVar(ps[k].name);
                    if (!ps[k].type.empty() && sexp::lower(ps[k].type) != "object") {
                        vector<Type *> ts;
                        Type * t = dom->getModificableType(ps[k].type.c_str());
                        if (t)
                            ts.push_back(t);
                        setTypes(v, ts);
                    }
                    ct->addParameter(v);
                }
            }
            tasks[name] = ct;
        }

        // 2) metodos: se agrupan por la tarea de su :task
        struct PendingMethod {
            string mname;
            Method * method;
        };
        vector<const Node *> meths = findSections(body, ":method");
        for (size_t i = 0; i < meths.size(); i++) {
            const Node & sec = *meths[i];
            string mname = sec.kids.size() > 1 ? sec.kids[1].atom : "";
            map<string, Node> f = fieldsOf(sec, 2);
            map<string, Node>::const_iterator tit = f.find(":task");
            if (tit == f.end()) {
                diag->warning("metodo " + mname + " sin :task, se omite");
                continue;
            }
            const Node & taskHead = tit->second;
            if (taskHead.kids.empty())
                continue;
            string tname = taskHead.kids[0].atom;
            if (!tasks.count(tname)) {
                diag->warning("metodo " + mname + " para tarea no declarada: " + tname);
                CompoundTask * ct = new CompoundTask(engine, nameId(tname), newMeta(tname));
                tasks[tname] = ct;
            }
            CompoundTask * ct = tasks[tname];

            Method * m = new Method(engine, newMeta(mname), ct);
            // los parametros de la tarea ya estan en el metodo (renombrados)
            KeyList base = *m->getParameters();

            Scope sc;
            // argumentos del :task -> parametros de la tarea
            for (size_t pos = 0; pos + 1 < taskHead.kids.size() && pos < base.size(); pos++) {
                const Node & arg = taskHead.kids[pos + 1];
                if (!arg.list && isVariableName(arg.atom))
                    sc.vars[arg.atom] = base[pos];
            }
            // parametros propios del metodo (los que no aporta la tarea)
            vector<pkey> locals;
            // los de la tarea ya estan ligados: no necesitan guarda
            set<int> taskParams;
            for (size_t i = 0; i < base.size(); i++)
                taskParams.insert(base[i].first);
            map<string, Node>::const_iterator pit = f.find(":parameters");
            if (pit != f.end()) {
                vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
                for (size_t k = 0; k < ps.size(); k++) {
                    if (sc.vars.count(ps[k].name))
                        continue;
                    pkey v = makeVar(ps[k].name);
                    sc.vars[ps[k].name] = v;
                    locals.push_back(v);
                    // NO se anaden como parametros del metodo: en HPDL los
                    // parametros del metodo son los de su tarea y el motor
                    // empareja ambas listas posicion a posicion. Las variables
                    // propias del metodo viven solo en su red/precondicion.
                    if (!ps[k].type.empty() && sexp::lower(ps[k].type) != "object") {
                        vector<Type *> ts;
                        Type * t = dom->getModificableType(ps[k].type.c_str());
                        if (t)
                            ts.push_back(t);
                        setTypes(v, ts);
                    }
                }
            }
            map<string, Node>::const_iterator g = f.find(":precondition");
            Goal * pre = 0;
            if (g != f.end())
                pre = goal(g->second, &sc);
            if (f.count(":constraints"))
                diag->warning("metodo " + mname + ": :constraints omitidas (HPDL no las expresa)");
            TaskNetwork * tn = network(f, &sc);
            addTypeGuards(&pre, tn, locals, taskParams);
            m->setPrecondition(pre);
            m->setTaskNetwork(tn);
            ct->addMethod(m);
        }

        for (map<string, CompoundTask *>::iterator it = tasks.begin(); it != tasks.end(); ++it)
            dom->addTask(it->second);
    }
};

// ---------------------------------------------------------------------------
// Goals (fuera de la clase para poder recursar con varios tipos)
// ---------------------------------------------------------------------------

Goal * Builder::goal(const Node & original, Scope * sc) {
    Node n = rewriteEquality(original);
    if (!n.list)
        return 0;
    string h = head(n);

    if (h == "same" || (h == "=" && n.kids.size() == 3 && !isNumber(n.kids[1]) &&
                        !isNumber(n.kids[2]))) {
        // igualdad entre objetos: se declara `same` y se usa como literal
        ensureSamePredicate();
        Node same = n;
        same.kids[0] = sexp::atom("same");
        return literalGoal(same, sc, true);
    }

    if (n.kids.empty())
        return 0;

    if (h == "and") {
        AndGoal * ag = new AndGoal(engine);
        for (size_t i = 1; i < n.kids.size(); i++) {
            Goal * g = goal(n.kids[i], sc);
            if (g)
                ag->addGoalByRef(g);
        }
        return ag;
    }
    if (h == "or") {
        OrGoal * og = new OrGoal(engine);
        for (size_t i = 1; i < n.kids.size(); i++) {
            Goal * g = goal(n.kids[i], sc);
            if (g)
                og->addGoalByRef(g);
        }
        return og;
    }
    if (h == "not" && n.kids.size() == 2) {
        Goal * g = goal(n.kids[1], sc);
        if (g)
            g->setPolarity(!g->getPolarity());
        return g;
    }
    if (h == "imply" && n.kids.size() == 3) {
        return new ImplyGoal(engine, (Goal *) goal(n.kids[1], sc), (Goal *) goal(n.kids[2], sc));
    }
    if (h == "forall" && n.kids.size() == 3) {
        ForallGoal * fg = new ForallGoal(engine);
        vector<TypedItem> vs = typedPairs(n.kids[1].kids, 0);
        for (size_t i = 0; i < vs.size(); i++) {
            pkey v = makeVar(vs[i].name);
            sc->vars[vs[i].name] = v;
            fg->addParameter(v);
            if (!vs[i].type.empty() && sexp::lower(vs[i].type) != "object") {
                vector<Type *> ts;
                Type * t = dom->getModificableType(vs[i].type.c_str());
                if (t)
                    ts.push_back(t);
                setTypes(v, ts);
            }
        }
        fg->setGoal(goal(n.kids[2], sc));
        return fg;
    }
    if (h == "exists" && n.kids.size() == 3) {
        ExistsGoal * eg = new ExistsGoal(engine);
        vector<TypedItem> vs = typedPairs(n.kids[1].kids, 0);
        for (size_t i = 0; i < vs.size(); i++) {
            pkey v = makeVar(vs[i].name);
            sc->vars[vs[i].name] = v;
            eg->addParameter(v);
            if (!vs[i].type.empty() && sexp::lower(vs[i].type) != "object") {
                vector<Type *> ts;
                Type * t = dom->getModificableType(vs[i].type.c_str());
                if (t)
                    ts.push_back(t);
                setTypes(v, ts);
            }
        }
        eg->setGoal(goal(n.kids[2], sc));
        return eg;
    }
    if (h == "!" && n.kids.size() == 2) {
        CutGoal * cg = new CutGoal(engine);
        cg->setGoal(goal(n.kids[1], sc));
        return cg;
    }
    if (h == "=" || h == "!=" || h == "<>" || h == "<" || h == "<=" || h == ">" || h == ">=") {
        if (h == "=" || h == "same") {
            // igualdad entre objetos: se declara `same` y se deja como literal
            ensureSamePredicate();
            Node same = n;
            same.kids[0] = sexp::atom("same");
            return literalGoal(same, sc, true);
        }
        if (h == "same")
            return literalGoal(n, sc, true);
        return comparation(n, sc);
    }
    if (h == "same")
        return literalGoal(n, sc, true);

    return literalGoal(n, sc, true);
}

} // namespace

// ---------------------------------------------------------------------------
// API publica
// ---------------------------------------------------------------------------

bool readWholeFile(const char * fileName, std::string * content) {
    ifstream f(fileName, ios::in | ios::binary);
    if (!f.is_open())
        return false;
    ostringstream ss;
    ss << f.rdbuf();
    *content = ss.str();
    return true;
}

bool looksLike(const std::string & text) {
    vector<Node> forms;
    string err;
    if (!parse(text, &forms, &err)) {
        string low = sexp::lower(text);
        return low.find(":hierarchy") != string::npos ||
               low.find(":ordered-subtasks") != string::npos ||
               low.find(":ordered-tasks") != string::npos ||
               low.find("method-preconditions") != string::npos;
    }
    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define)
        return false;

    vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    const Node * req = findSection(body, ":requirements");
    if (req) {
        for (size_t k = 1; k < req->kids.size(); k++) {
            if (req->kids[k].list)
                continue;
            string r = sexp::lower(req->kids[k].atom);
            if (r == ":hierarchy" || r == ":ordered-subtasks" || r == ":ordered-tasks" ||
                r == ":method-preconditions" || r == ":task-preconditions")
                return true;
        }
    }
    if (findSection(body, ":htn"))
        return true;
    // un (:goal ...) en el problema indica PDDL/HDDL clasico: HPDL usa
    // (:tasks-goal ...) y rechaza el goal plano
    if (findSection(body, ":goal"))
        return true;
    if (findSection(body, ":method"))
        return true;

    vector<const Node *> ts = findSections(body, ":task");
    for (size_t i = 0; i < ts.size(); i++) {
        bool nested = false;
        for (size_t k = 2; k < ts[i]->kids.size() && !nested; k++)
            if (ts[i]->kids[k].list && head(ts[i]->kids[k]) == ":method")
                nested = true;
        if (!nested)
            return true;
    }
    return false;
}

bool loadDomain(const std::string & text, const std::string & origin, Domain * domain,
                Diagnostics * diag, DomainInfo * info) {
    diag->file = origin;
    vector<Node> forms;
    string err;
    if (!parse(text, &forms, &err)) {
        diag->error("HDDL: " + err);
        return false;
    }
    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define || define->kids.size() < 2 || !define->kids[1].list) {
        diag->error("HDDL: no se encontro (define (domain ...))");
        return false;
    }

    domain->setDomainName(define->kids[1].kids.size() > 1
                              ? define->kids[1].kids[1].atom.c_str()
                              : "domain");
    domain->loaded = true;

    vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    Engine * engine = domain->getEngine();
    Builder b(engine, domain, 0, diag, (int) engine->getAPI()->files.size());

    vector<string> typeOrder;
    map<string, string> typeParents;
    b.buildTypes(findSection(body, ":types"), &typeOrder, &typeParents);
    b.buildConstants(findSection(body, ":constants"));
    b.buildPredicates(findSection(body, ":predicates"), &typeOrder, typeParents);
    b.buildActions(body);
    b.buildTasks(body);

    // requisitos: el motor solo necesita saber que hay HTN
    domain->addRequirement("strips");
    domain->addRequirement(":htn-expansion");

    // comprobacion de redes, igual que hace la gramatica HPDL
    bool changes = true;
    while (changes) {
        changes = false;
        tasktablecit i, e = domain->getEndTask();
        for (i = domain->getBeginTask(); i != e; i++) {
            if (!(*i).second->isCompoundTask())
                continue;
            CompoundTask * ct = (CompoundTask *) (*i).second;
            methodcit j, em = ct->getEndMethod();
            for (j = ct->getBeginMethod(); j != em; j++) {
                TaskNetwork * tn = (*j)->getTaskNetwork();
                if (tn && !tn->isWellDefined(diag->out, &changes)) {
                    diag->error(string("red de tareas mal definida en la tarea `") +
                                ct->getName() + "'");
                }
            }
        }
    }
    if (info) {
        info->typeMembers = b.typeMemberTypes;
        info->typeParents = b.typeParents;
        info->constants = b.constTypes;
        for (map<int, Node>::const_iterator a = b.actPre.begin(); a != b.actPre.end(); ++a)
            info->actionPreconditions.push_back(make_pair(a->first, sexp::dump(a->second)));
    }
    return diag->errors == 0;
}

bool loadProblem(const std::string & text, const std::string & origin, Problem * problem,
                 Diagnostics * diag, const DomainInfo & info) {
    diag->file = origin;
    vector<Node> forms;
    string err;
    if (!parse(text, &forms, &err)) {
        diag->error("HDDL: " + err);
        return false;
    }
    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define || define->kids.size() < 2 || !define->kids[1].list) {
        diag->error("HDDL: no se encontro (define (problem ...))");
        return false;
    }
    problem->setProblemName(define->kids[1].kids.size() > 1
                                ? define->kids[1].kids[1].atom.c_str()
                                : "problem");

    vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    Engine * engine = problem->getEngine();
    Domain * dom = engine->getDomain();
    Builder b(engine, dom, problem, diag, (int) engine->getAPI()->files.size());
    // recuperar las precondiciones del dominio (hacen falta para compilar :goal)
    for (size_t a = 0; a < info.actionPreconditions.size(); a++) {
        vector<Node> forms;
        string perr;
        if (sexp::parse(info.actionPreconditions[a].second, &forms, &perr) && forms.size() == 1)
            b.actPre[info.actionPreconditions[a].first] = forms[0];
    }

    // --- objetos -----------------------------------------------------------
    const Node * objSec = findSection(body, ":objects");
    vector<TypedItem> objects;
    if (objSec)
        objects = typedPairs(objSec->kids, 1);

    size_t i = 0;
    while (i < objects.size()) {
        vector<string> names;
        string t = objects[i].type;
        while (i < objects.size() && objects[i].type == t) {
            names.push_back(objects[i].name);
            i++;
        }
        vector<pkey> keys;
        for (size_t k = 0; k < names.size(); k++)
            keys.push_back(b.constant(names[k]));
        vector<string> types;
        if (!t.empty() && sexp::lower(t) != "object")
            types.push_back(t);
        b.typeConstants(keys, types);
    }

    // --- estado inicial ----------------------------------------------------
    const Node * initSec = findSection(body, ":init");
    if (initSec) {
        for (size_t k = 1; k < initSec->kids.size(); k++) {
            const Node & lit = initSec->kids[k];
            if (!lit.list || lit.kids.empty())
                continue;
            Builder::Scope sc;
            Literal * initLit = b.initialLiteral(initSec->kids[k], &sc);
            if (initLit)
                problem->addToInitialState(initLit);
        }
    }

    // --- objetivo ----------------------------------------------------------
    // Dos formas de decir que hay que hacer:
    //   (:htn :tasks ...)  red de tareas (lo nativo de HTN)
    //   (:goal (and ...))  objetivo PDDL, que se compila a una red de tareas
    //                      con una tarea `__goal_<predicado>` por literal
    const Node * htn = findSection(body, ":htn");
    const Node * goalSec = findSection(body, ":goal");
    TaskNetwork * goalNet = 0;

    if (htn) {
        map<string, Node> fields = fieldsOf(*htn, 1);
        Builder::Scope sc;
        goalNet = b.network(fields, &sc);
        if (fields.count(":constraints"))
            diag->warning(":constraints del :htn omitidas (HPDL no las expresa)");
        if (goalSec)
            diag->warning("el problema trae :htn y :goal; se planifica el :htn y el :goal "
                          "se ignora");
    }
    else if (goalSec) {
        if (info.actionPreconditions.empty()) {
            diag->error("no se puede compilar el :goal: el dominio se ha leido en HPDL, "
                        "que no expone las precondiciones de las acciones. Usa "
                        "(:tasks-goal ...) o un dominio HDDL");
            return false;
        }
        diag->warning("el problema no trae :htn: se compila el :goal a una red de tareas");
        const Node & g = goalSec->kids.size() > 1 ? goalSec->kids[1] : sexp::list();
        goalNet = b.compileGoal(g);
        if (!goalNet)
            return false;
        // las tareas __goal_* se han creado ahora: hay que resolver sus
        // candidatos (equivalente al preprocesamiento que hace loadDomain)
        bool ch = true;
        while (ch) {
            ch = false;
            tasktablecit i, e = dom->getEndTask();
            for (i = dom->getBeginTask(); i != e; i++) {
                if (!(*i).second->isCompoundTask())
                    continue;
                CompoundTask * c = (CompoundTask *) (*i).second;
                methodcit j, em = c->getEndMethod();
                for (j = c->getBeginMethod(); j != em; j++) {
                    TaskNetwork * tn = (*j)->getTaskNetwork();
                    if (tn)
                        tn->isWellDefined(diag->out, &ch);
                }
            }
        }
    }
    else {
        diag->error("el problema no tiene :htn ni :goal");
        return false;
    }

    // --- hechos de las guardas de tipo -------------------------------------
    // Se generan despues de montar el objetivo porque compilar un :goal puede
    // introducir guardas nuevas (dominios sin metodos, solo acciones).
    vector<TypedItem> terms = objects;
    for (size_t k = 0; k < info.constants.size(); k++)
        terms.push_back(TypedItem(info.constants[k].first, info.constants[k].second));

    vector<string> guardTypes = info.typeMembers;
    for (size_t k = 0; k < b.typeMemberTypes.size(); k++)
        if (find(guardTypes.begin(), guardTypes.end(), b.typeMemberTypes[k]) == guardTypes.end())
            guardTypes.push_back(b.typeMemberTypes[k]);

    for (size_t t = 0; t < guardTypes.size(); t++) {
        const string & tp = guardTypes[t];
        int id = b.typeMemberId(tp);
        for (size_t k = 0; k < terms.size(); k++) {
            string cur = terms[k].type;
            bool member = false;
            for (int guard = 0; guard < 32 && !cur.empty() && cur != "object"; guard++) {
                if (sexp::lower(cur) == sexp::lower(tp)) {
                    member = true;
                    break;
                }
                if (!info.typeParents.count(cur))
                    break;
                cur = info.typeParents.at(cur);
            }
            if (!member)
                continue;
            LiteralEffect * g = new LiteralEffect(b.engine, id, b.newMeta("type_member_" + sanitize(tp)));
            g->addParameter(b.constant(terms[k].name));
            problem->addToInitialState(g);
        }
    }

    // --- igualdad entre objetos -------------------------------------------
    if (SearchDictionary(&dom->ldictionary, "same") != dom->ldictionary.end()) {
        int id = SearchDictionary(&dom->ldictionary, "same")->second;
        for (size_t k = 0; k < terms.size(); k++) {
            LiteralEffect * s = new LiteralEffect(b.engine, id, b.newMeta("same"));
            s->addParameter(b.constant(terms[k].name));
            s->addParameter(b.constant(terms[k].name));
            problem->addToInitialState(s);
        }
    }

    bool changes = true;
    while (changes) {
        changes = false;
        if (!goalNet->isWellDefined(diag->out, &changes))
            diag->error("red de tareas objetivo mal definida");
    }
    problem->setInitialGoal(goalNet);
    return diag->errors == 0;
}

} // namespace hddl
