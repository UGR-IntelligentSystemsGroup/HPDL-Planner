/**
 * @file hddl.cpp
 * @brief HDDL frontend -> Domain/Problem (see hddl.hh).
 *
 * This file is the "compilation" layer of the frontend: it walks the tree of
 * S expressions and builds the internal planner objects by calling the
 * same API the HPDL grammar uses (Domain::addTask, addLiteral, TermTable,
 * CompoundTask/Method/TaskNetwork...). There is no intermediate text or reparsing.
 */

#include "input/hddl/hddl.hh"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "core/common/constants.hh"
#include "core/common/constantsymbol.hh"
#include "core/common/parameterContainer.hh"
#include "core/common/termTable.hh"
#include "core/common/type.hh"
#include "core/common/variablesymbol.hh"
#include "core/htn/task.hh"
#include "core/common/meta.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "core/htn/compoundtask.hh"
#include "core/htn/method.hh"
#include "core/htn/primitivetask.hh"
#include "core/htn/taskheader.hh"
#include "core/htn/tasknetwork.hh"
#include "bindings/python/pyDefFunction.hh"
#include "core/lang/axiom.hh"
#include "core/lang/effects/andEffect.hh"
#include "core/lang/effects/fluentEffect.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/lang/effects/foralleffect.hh"
#include "core/lang/effects/wheneffect.hh"
#include "core/lang/effects/timeLineLitEffect.hh"
#include "core/constraints/timeInterval.hh"
#include "core/constraints/timeStamped.hh"
#include "core/lang/fluentConstant.hh"
#include "core/lang/fluentLiteral.hh"
#include "core/lang/fluentNumber.hh"
#include "core/lang/fluentOperator.hh"
#include "core/lang/fluentVar.hh"
#include "core/lang/function.hh"
#include "core/lang/goals/andGoal.hh"
#include "core/lang/goals/comparationGoal.hh"
#include "core/lang/goals/cutgoal.hh"
#include "core/lang/goals/existsgoal.hh"
#include "core/lang/goals/forallgoal.hh"
#include "core/lang/goals/implyGoal.hh"
#include "core/lang/goals/literalgoal.hh"
#include "core/lang/goals/orGoal.hh"
#include "input/hddl/sexp.hh"
#include "core/engine/engine.hh"
#include "input/papi.hh"

using namespace std;
using namespace sexp;


namespace hddl {

// ---------------------------------------------------------------------------
// Diagnostics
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
// Tree utilities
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

/// Extracts the "key :value" pairs of a section (method, :htn...).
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

/// Typed PDDL list: `?x ?y - type ?z - other`.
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

/// Valid HPDL name for a type (dashes are not valid as an identifier).
string sanitize(const string & t) {
    string r(t);
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] == '-')
            r[i] = '_';
    return r;
}

/// Known keyword fields of each section: any other one is reported and dropped.
const set<string> & actionFields() {
    static const set<string> f = { ":parameters", ":precondition", ":effect" };
    return f;
}

const set<string> & durativeActionFields() {
    static const set<string> f = { ":parameters", ":duration", ":condition", ":effect" };
    return f;
}

const set<string> & methodFields() {
    static const set<string> f = { ":task",        ":parameters", ":precondition",
                                   ":constraints", ":subtasks",   ":ordered-subtasks",
                                   ":ordered-tasks", ":tasks",    ":ordering" };
    return f;
}

const set<string> & taskFields() {
    static const set<string> f = { ":parameters" };
    return f;
}

const set<string> & htnFields() {
    static const set<string> f = { ":parameters",       ":constraints", ":tasks",
                                   ":subtasks",         ":ordered-subtasks",
                                   ":ordered-tasks",    ":ordering" };
    return f;
}

const set<string> & problemSections() {
    static const set<string> f = { ":domain", ":requirements", ":objects",
                                   ":init",   ":htn",          ":goal" };
    return f;
}

/**
 * Sections of a domain `define` the frontend reads. It is exactly the list of
 * `findSection`/`findSections` calls of `loadDomain`: anything else is a
 * section the model does not carry, so it is reported instead of being
 * dropped in silence (a domain-level `:constraints`, included).
 */
const set<string> & domainSections() {
    static const set<string> f = { ":requirements",   ":types",    ":constants",
                                   ":predicates",     ":functions", ":derived",
                                   ":action",         ":durative-action",
                                   ":task",           ":method" };
    return f;
}

/// Copy of the tree replacing atoms according to `m`.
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
// Builder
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
    /// id of the synthesized `same` predicate
    int sameId;
    /// id of the `noop-empty` action if some method has no subtasks
    int noopId;
    /// types for which `type_member_<type>` has been declared
    vector<string> typeMemberTypes;
    /// type hierarchy (type -> supertype) for the problem facts
    map<string, string> typeParents;
    /// domain constants with their type (for the problem guards)
    vector<pair<string, string> > constTypes;
    /// precondition tree of each action (to compile :goal)
    map<int, Node> actPre;
    /// cache literal -> already created `__goal_*` task
    map<string, int> achieverCache;
    /// name of each `__goal_*` task (the TaskHeader needs it as meta)
    map<int, string> achieverName;
    /// the domain declares :conditional-effects (only used to warn otherwise)
    bool conditionalEffects;
    /// one warning per domain when :when/:forall effects use it undeclared
    bool warnedWhen;
    bool warnedForall;
    /// counter for the synthetic tasks of the richer :goal forms
    int goalSynthCounter = 0;
    /// cache `predicate/arity` -> synthetic variable achiever task
    map<string, int> varAchieverCache;
    /// true when the goal carries checks (negation or equality): every network
    /// of the compilation is then a chain so the checks run after the achievers
    bool goalNeedsOrder = false;

    Builder(Engine * e, Domain * d, Problem * p, Diagnostics * g, int fid)
        : engine(e), dom(d), prob(p), diag(g), fileid(fid), sameId(-1), noopId(-1),
          conditionalEffects(false), warnedWhen(false), warnedForall(false) {
        tt = e->getTermTable();
    }

    // --- symbols ----------------------------------------------------------
    int newMeta(const string & name) {
        int mid = (int) dom->metainfo.size();
        dom->metainfo.push_back(new Meta(name.c_str(), 0, fileid));
        return mid;
    }

    /// Meta of a task header (it needs `candidates` for resolution).
    int newMetaTH(const string & name) {
        int mid = (int) dom->metainfo.size();
        dom->metainfo.push_back(new MetaTH(name.c_str(), 0, fileid));
        return mid;
    }

    /// Identifier of the name (shared by predicates, actions and tasks).
    int nameId(const string & name) {
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
        if (it != dom->ldictionary.end())
            return it->second;
        int id = engine->takeId();
        dom->ldictionary.insert(make_pair(name, id));
        return id;
    }

    /// Creates a new variable and returns its term key.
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

    /// Constant of the problem/domain (registered only once).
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
     * Types declared by predicate `id` at position `pos` (empty if the
     * predicate does not exist or declares no type there). Functions are
     * declared as literals too, so it serves both.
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

    /// Types denoted by a type expression: `t` or `(either t1 t2 ...)`.
    void collectTypes(const Node & t, vector<Type *> * out) {
        if (t.list) {
            for (size_t i = 1; i < t.kids.size(); i++)
                collectTypes(t.kids[i], out);
            return;
        }
        if (sexp::lower(t.atom) == "object")
            return;
        Type * tp = dom->getModificableType(t.atom.c_str());
        if (!tp)
            tp = const_cast<Type *>(dom->addType(t.atom.c_str()));
        if (tp && find(out->begin(), out->end(), tp) == out->end())
            out->push_back(tp);
    }

    /// Typed list whose types may be `(either ...)`: `?x ?y - thing ?z - (either a b)`.
    struct TypedParam {
        string name;
        vector<Type *> types;
    };
    vector<TypedParam> typedParams(const vector<Node> & items, size_t from) {
        vector<TypedParam> out;
        vector<string> pending;
        for (size_t i = from; i < items.size(); i++) {
            const Node & e = items[i];
            if (!e.list && e.atom == "-") {
                if (i + 1 < items.size()) {
                    vector<Type *> ts;
                    collectTypes(items[i + 1], &ts);
                    for (size_t k = 0; k < pending.size(); k++) {
                        TypedParam p;
                        p.name = pending[k];
                        p.types = ts;
                        out.push_back(p);
                    }
                    pending.clear();
                    i++;
                }
                continue;
            }
            if (!e.list)
                pending.push_back(e.atom);
        }
        for (size_t k = 0; k < pending.size(); k++) {
            TypedParam p;
            p.name = pending[k];
            out.push_back(p);
        }
        return out;
    }

    // --- variable scope --------------------------------------------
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

    /**
     * Adds the typed variables of a `(?x ?y - type ...)` list to a quantifier
     * (`ParameterContainer`: a ForallGoal, an ExistsGoal or a ForallEffect)
     * and binds them in the scope, so the body resolves them. It is what the
     * HPDL grammar does with `variable_typed_list`.
     */
    void quantifiedVariables(const Node & varList, Scope * sc, ParameterContainer * pc) {
        vector<TypedItem> vs = typedPairs(varList.kids, 0);
        for (size_t i = 0; i < vs.size(); i++) {
            pkey v = makeVar(vs[i].name);
            sc->vars[vs[i].name] = v;
            pc->addParameter(v);
            if (!vs[i].type.empty() && sexp::lower(vs[i].type) != "object") {
                vector<Type *> ts;
                Type * t = dom->getModificableType(vs[i].type.c_str());
                if (t)
                    ts.push_back(t);
                setTypes(v, ts);
            }
        }
    }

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
        // (= ?a ?b) between objects -> (same ?a ?b); with numbers it is left as is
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

    /**
     * True when the polynomial atom `(name args...)` names a declared function
     * (the engine stores function definitions as literals of the table, so the
     * declaration is a literal with `isFunction()`).
     */
    bool isDeclaredFunction(const string & name) {
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
        if (it == dom->ldictionary.end())
            return false;
        LiteralTableRange r = dom->getLiteralRange(it->second);
        for (literaltablecit i = r.first; i != r.second; ++i)
            if ((*i).second->isFunction())
                return true;
        return false;
    }

    /**
     * Splits a function application `(fuel-left ?v)` into the declared function
     * it names and its typed arguments: the `f_head_ref` of the HPDL grammar.
     * The id is the one of the `:functions` declaration (the same `ldictionary`
     * entry predicates use), the arguments are typed with the types the
     * declaration gives them, as `makeLiteral` does for predicates.
     */
    bool applicationParts(const Node & n, Scope * sc, int * id, string * name,
                          vector<pkey> * params) {
        if (!n.list || n.kids.empty() || n.kids[0].list) {
            diag->error("se esperaba una funcion aplicada: " + sexp::dump(n));
            return false;
        }
        *name = n.kids[0].atom;
        ldictionaryit it = SearchDictionary(&dom->ldictionary, name->c_str());
        if (it == dom->ldictionary.end() || !isDeclaredFunction(*name)) {
            diag->error("funcion no declarada: `" + *name + "'");
            return false;
        }
        *id = it->second;
        for (size_t i = 1; i < n.kids.size(); i++) {
            bool ok = true;
            pkey k = term(n.kids[i], sc, &ok);
            if (!ok)
                return false;
            if (tt->isVariable(k))
                setTypes(k, predicateTypes(*id, (int) i - 1));
            params->push_back(k);
        }
        // the grammar checks the application against the declared functions of
        // the same name (`unify3` on the parameter lists)
        bool matches = false;
        LiteralTableRange r = dom->getLiteralRange(*id);
        for (literaltablecit i = r.first; i != r.second && !matches; ++i) {
            if (!(*i).second->isFunction() || (*i).second->sizep() != (int) params->size())
                continue;
            Unifier u(engine);
            if (unify3(params, (*i).second->getParameters(), &u))
                matches = true;
        }
        if (!matches) {
            diag->error("(7) No matching predicate for `" + sexp::dump(n) + "'");
            return false;
        }
        return true;
    }

    FluentLiteral * fluentLiteral(const Node & n, Scope * sc) {
        int id = -1;
        string name;
        vector<pkey> params;
        if (!applicationParts(n, sc, &id, &name, &params))
            return 0;
        FluentLiteral * fl = new FluentLiteral(engine, id, newMeta(name));
        for (size_t i = 0; i < params.size(); i++)
            fl->addParameter(params[i]);
        return fl;
    }

    /// Binary/unary arithmetic operator of a numeric expression, 0 if unknown.
    bool arithmeticOperator(const string & h, Operation * op, bool * unary) const {
        *unary = false;
        if (h == "+")
            *op = OADD;
        else if (h == "-")
            *op = OSUBSTRACT;
        else if (h == "*")
            *op = OTIMES;
        else if (h == "/")
            *op = ODIVIDE;
        else if (h == ":pow")
            *op = OPOW;
        else if (h == ":abs") {
            *op = UABS;
            *unary = true;
        }
        else if (h == ":sqrt") {
            *op = USQRT;
            *unary = true;
        }
        else
            return false;
        return true;
    }

    /**
     * Numeric expression, the `fluent_exp` of the HPDL grammar: a number, a
     * variable or constant, an arithmetic operation and a function application.
     */
    Evaluable * evaluable(const Node & n, Scope * sc) {
        if (isNumber(n))
            return new FluentNumber(engine, atof(n.atom.c_str()));
        if (n.list) {
            if (n.kids.empty() || n.kids[0].list) {
                diag->error("expresion numerica mal formada: " + sexp::dump(n));
                return 0;
            }
            string h = sexp::lower(head(n));
            Operation op = OADD;
            bool unary = false;
            if (arithmeticOperator(h, &op, &unary)) {
                // binary: (op e1 e2); unary: (op e1) and, only for `-`, the
                // two-operand `(- e1 e2)` of the grammar's unary_op + silly_exp
                bool one = n.kids.size() == 2;
                bool two = n.kids.size() == 3;
                bool okArity = two || (one && (unary || op == OSUBSTRACT));
                if (!okArity) {
                    diag->error("operacion numerica con numero de operandos invalido: " +
                                sexp::dump(n));
                    return 0;
                }
                Evaluable * first = evaluable(n.kids[1], sc);
                Evaluable * second = two ? evaluable(n.kids[2], sc) : 0;
                if (!first || (two && !second)) {
                    delete first;
                    delete second;
                    return 0;
                }
                FluentOperator * fo = new FluentOperator(engine, op);
                fo->setFirst(first);
                if (two)
                    fo->setSecond(second);
                return fo;
            }
            return fluentLiteral(n, sc);
        }
        bool ok = true;
        pkey k = term(n, sc, &ok);
        if (!ok)
            return 0;
        if (tt->isVariable(k))
            return new FluentVar(engine, &k);
        return new FluentConstant(engine, k);
    }

    /// True when the operand of `=` makes it a numeric equality, not object equality.
    bool numericOperand(const Node & n) const { return n.list || isNumber(n); }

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
     * A task network variable that does not appear in the precondition of the
     * method would be left free on expansion (the engine does not rename the
     * locals), and applying the effect would abort. They are bound with type
     * guards, just as pandaPIparser does.
     */
    void addTypeGuards(Goal ** pre, TaskNetwork * tn, const vector<pkey> & locals,
                       const set<int> & skip,
                       const vector<Goal *> & narrow = vector<Goal *>()) {
        vector<Goal *> guards;
        set<int> done;
        // 1) the method's own parameters: one by one, like pandaPIparser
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
        // 1b) task parameters whose method parameter declares a narrower sort
        for (size_t i = 0; i < narrow.size(); i++)
            guards.push_back(narrow[i]);
        // 2) variables that only appear in the task network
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
        // the guards go first: it is the order pandaPIparser uses and the one that
        // best exploits the type restriction when unifying
        AndGoal * ag = new AndGoal(engine);
        for (size_t i = 0; i < guards.size(); i++)
            ag->addGoalByRef(guards[i]);
        if (*pre) {
            if ((*pre)->isAndGoal() && (*pre)->getPolarity()) {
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
    // --- compilation of the :goal to a task network ------------------------
    /**
     * Flattens an `(and ...)` into literals.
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

    /// Walks an effect collecting its literals.
    /// (dynamic_cast: the subclasses' `isAndEffect()` are not const and on a
    /// const pointer the base version would be called, which returns false.)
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

    /// Is it a positive atomic literal? (what can be "achieved")
    bool isPositiveAtom(const Node & n) {
        if (!n.list || n.kids.empty() || n.kids[0].list)
            return false;
        string h = head(n);
        return h != "not" && h != "and" && h != "or" && h != "forall" && h != "exists" &&
               h != "imply" && h != "=" && h != "same";
    }

    /// Canonical key of a literal (for the cache and cycle detection).
    string literalKey(const Node & n) { return sexp::lower(sexp::dump(n)); }

    /**
     * Compiles a PDDL goal into a task network by regression:
     *
     *   __goal_<k>_<pred>   is satisfied by one method per action producing it;
     *                       that method requires as subtasks the positive
     *                       preconditions of the action (which are in turn
     *                       `__goal_*`, recursively) and then the action.
     *
     * In addition each task has an `already` method (precondition = the literal
     * itself, no subtasks) for the case where it already holds.
     *
     * Negative literals of a precondition cannot be "achieved": they are
     * left as a method condition. `chain` avoids cycles; `depth` bounds the
     * recursion (if exceeded, the precondition is left as a normal condition).
     */
    int achieverFor(const Node & lit, set<string> * chain, int depth) {
        if (!isPositiveAtom(lit) || depth > 6)
            return -1;
        string key = literalKey(lit);
        map<string, int>::const_iterator cached = achieverCache.find(key);
        if (cached != achieverCache.end())
            return cached->second;
        if (chain->count(key))
            return -1; // cycle: no achiever is generated for this literal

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
            // a subgoal with free variables (e.g. `(on ?x b)` taken from
            // the precondition of another action) is not a concrete goal: it is
            // left as a condition and is bound by the type guards
            if (isVariableName(headNode.kids[a].atom))
                return -1;
            gargs.push_back(constant(headNode.kids[a].atom));
        }

        ostringstream tn;
        tn << "__goal_" << achieverCache.size() << "_" << pname;
        string tname = tn.str();
        int tid = nameId(tname);
        CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
        // it is marked before going down to cut the recursion
        achieverCache[key] = tid;
        achieverName[tid] = tname;

        chain->insert(key);

        // --- "already holds" method ----------------------------------------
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

        // --- one method per action producing the literal -------------------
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

                // bind the effect parameters with those of the goal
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

                // precondition of the action: positives -> subtasks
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
                    tnw->link(idx[s], aidx); // subgoals before the action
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

    /// A compiled part of the goal: the task and the parameters of its header.
    /// Ground tasks carry none; `exists` carries one variable per quantified one.
    struct GoalPart {
        int tid;
        vector<pkey> params;
        bool check;
        GoalPart(int t = -1, const vector<pkey> & p = vector<pkey>(), bool c = false)
            : tid(t), params(p), check(c) {}
    };

    void goalUnsupported(const string & why, const Node & n) {
        diag->error("parte del :goal no compilable a tareas (" + why + "): " + sexp::dump(n));
    }

    bool isSimpleTerm(const Node & n) const {
        return !n.list && !isVariableName(n.atom);
    }

    /// Does the formula carry a check (negated literal or object equality)?
    bool formulaHasCheck(const Node & n) const {
        if (!n.list || n.kids.empty() || n.kids[0].list)
            return false;
        string h = sexp::lower(head(n));
        if (h == "not" || h == "=" || h == "same")
            return true;
        for (size_t i = 1; i < n.kids.size(); i++)
            if (formulaHasCheck(n.kids[i]))
                return true;
        return false;
    }

    TaskHeader * goalHeader(const GoalPart & part) {
        TaskHeader * th = new TaskHeader(engine, part.tid,
            newMetaTH(achieverName.count(part.tid) ? achieverName[part.tid] : "goal"));
        for (size_t i = 0; i < part.params.size(); i++)
            th->addParameter(part.params[i]);
        return th;
    }

    /**
     * Network for a list of compiled parts. With `goalNeedsOrder` the parts are
     * chained so every check is expanded after all the achievers (the checks
     * have no effects, and the engine's agenda does not reliably postpone a
     * task whose link has been rewritten by an expansion: a parallel leaf set
     * pushes its successor as soon as one leaf completes). Without checks the
     * parts stay parallel, as plain goals always did.
     */
    TaskNetwork * goalNetwork(const vector<GoalPart> & parts, bool ordered) {
        TaskNetwork * net = new TaskNetwork(engine);
        if (parts.empty()) {
            TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
            net->addTask(th);
            net->fixTaskNetwork();
            return net;
        }
        // achievers first, checks last (each group in the order written)
        vector<const GoalPart *> seq;
        for (size_t i = 0; i < parts.size(); i++)
            if (!parts[i].check)
                seq.push_back(&parts[i]);
        for (size_t i = 0; i < parts.size(); i++)
            if (parts[i].check)
                seq.push_back(&parts[i]);
        vector<int> idx;
        for (size_t i = 0; i < seq.size(); i++)
            idx.push_back(net->addTask(goalHeader(*seq[i])));
        if (ordered)
            for (size_t i = 0; i + 1 < idx.size(); i++)
                net->link(idx[i], idx[i + 1]);
        net->fixTaskNetwork();
        return net;
    }

    /**
     * A check task: a compound task whose only method has the condition as its
     * precondition and an empty (`noop-empty`, inline) network. It changes no
     * state; it is placed after the achievers by the chained network.
     */
    int makeCheckTask(const Node & cond) {
        ostringstream tn;
        tn << "__goal_chk_" << goalSynthCounter++;
        string tname = tn.str();
        int tid = nameId(tname);
        CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
        Method * m = new Method(engine, newMeta("m_" + tname), ct);
        Scope sc;
        Goal * pre = goal(cond, &sc);
        if (!pre) {
            diag->error("no se pudo compilar la condicion del :goal: " + sexp::dump(cond));
            return -1;
        }
        m->setPrecondition(pre);
        TaskNetwork * tnw = new TaskNetwork(engine);
        TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
        tnw->addTask(th);
        tnw->fixTaskNetwork();
        m->setTaskNetwork(tnw);
        ct->addMethod(m);
        dom->addTask(ct);
        achieverName[tid] = tname;
        return tid;
    }

    /**
     * Synthetic achiever task for a predicate whose arguments may be variables
     * (the witness of an `exists`): `__goal_v<k>_<pred>` with one parameter per
     * argument position (typed as the predicate declares). One `already` method
     * (the predicate itself as precondition, empty network) and one method per
     * action whose positive effect produces the predicate. The action's effect
     * variables are mapped to the task parameters (constant effect arguments
     * add a `(same ?param c)` condition); its remaining parameters become type
     * guarded locals and its precondition is regressed the same way the ground
     * achievers do, using this same task for positive variable preconditions.
     */
    int varAchieverFor(int pid, const string & pname, int arity, set<string> * chain, int depth) {
        if (depth > 6)
            return -1;
        string key = "v:" + sexp::lower(pname) + "/" + std::to_string(arity);
        map<string, int>::const_iterator cached = varAchieverCache.find(key);
        if (cached != varAchieverCache.end())
            return cached->second;
        if (chain->count(key))
            return -1;

        ostringstream tnss;
        tnss << "__goal_v" << goalSynthCounter++ << "_" << pname;
        string tname = tnss.str();
        int tid = nameId(tname);
        CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
        for (int pos = 0; pos < arity; pos++) {
            ostringstream vn;
            vn << "?gv" << tid << "_" << pos;
            pkey v = makeVar(vn.str());
            vector<Type *> ts = predicateTypes(pid, pos);
            if (!ts.empty())
                setTypes(v, ts);
            ct->addParameter(v);
        }
        varAchieverCache[key] = tid;
        achieverName[tid] = tname;
        chain->insert(key);

        // --- "already holds" method ----------------------------------------
        if ((int) ct->getParameters()->size() == arity) {
            Method * m = new Method(engine, newMeta("m_already_" + tname), ct);
            KeyList base = *m->getParameters();
            Scope sc;
            Node lit = sexp::list();
            lit.kids.push_back(sexp::atom(pname));
            for (int k = 0; k < arity; k++) {
                string nm = tt->getVariable(base[k])->getName();
                sc.vars[nm] = base[k];
                lit.kids.push_back(sexp::atom(nm));
            }
            m->setPrecondition(goal(lit, &sc));
            TaskNetwork * tnw = new TaskNetwork(engine);
            TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
            tnw->addTask(th);
            tnw->fixTaskNetwork();
            m->setTaskNetwork(tnw);
            ct->addMethod(m);
        }

        // --- one method per action producing the predicate -----------------
        tasktablecit it, e = dom->getEndTask();
        for (it = dom->getBeginTask(); it != e; ++it) {
            Task * t = (*it).second;
            if (!t->isPrimitiveTask() || t->getId() == noopId)
                continue;
            PrimitiveTask * act = (PrimitiveTask *) t;
            vector<const LiteralEffect *> leffs;
            collectLiteralEffects(act->getEffect(), &leffs);
            for (size_t em = 0; em < leffs.size(); em++) {
                const LiteralEffect * le = leffs[em];
                if (!le->getPol() || le->getId() != pid || le->sizep() != arity)
                    continue;

                ostringstream mn;
                mn << "m_" << tname << "_" << act->getName();
                Method * meth = new Method(engine, newMeta(mn.str()), ct);
                KeyList base = *meth->getParameters();
                if ((int) base.size() != arity)
                    continue;

                // scope of the method: the task parameters under their names
                Scope gsc;
                vector<string> baseNames;
                for (int k = 0; k < arity; k++) {
                    string bn = tt->getVariable(base[k])->getName();
                    baseNames.push_back(bn);
                    gsc.vars[bn] = base[k];
                }
                map<string, pkey> varMap;      // action var name -> pkey in the method
                map<string, string> ren;       // action var name -> target var name
                // (same ?param c) and (same ?param1 ?param2) conditions
                vector<pair<string, string> > samePairs;

                // positions of the predicate that hold a concrete object
                bool compatible = true;
                for (int k = 0; k < arity; k++) {
                    pkey ep = le->getParameter(k);
                    if (tt->isVariable(ep)) {
                        string an = tt->getVariable(ep)->getName();
                        map<string, pkey>::iterator vm = varMap.find(an);
                        if (vm != varMap.end()) {
                            // the same action variable fills two positions
                            string other = tt->getVariable(vm->second)->getName();
                            if (other != baseNames[k])
                                samePairs.push_back(make_pair(baseNames[k], other));
                        }
                        else {
                            varMap[an] = base[k];
                            ren[an] = baseNames[k];
                        }
                    }
                    else if (tt->isConstant(ep)) {
                        samePairs.push_back(make_pair(baseNames[k],
                            tt->getConstant(ep)->getName()));
                    }
                    else
                        compatible = false;
                }
                if (!compatible)
                    continue;

                // the action parameters not fixed by the effect are locals
                vector<pkey> locals;
                for (keylistcit p = act->parametersBegin(); p != act->parametersEnd(); p++) {
                    if (!tt->isVariable(*p))
                        continue;
                    string an = tt->getVariable(*p)->getName();
                    if (varMap.count(an))
                        continue;
                    ostringstream fn;
                    fn << an << "_l" << goalSynthCounter++;
                    pkey fv = makeVar(fn.str());
                    vector<Type *> aty = *tt->getVariable(*p)->getTypes();
                    if (!aty.empty())
                        setTypes(fv, aty);
                    varMap[an] = fv;
                    ren[an] = fn.str();
                    gsc.vars[fn.str()] = fv;
                    locals.push_back(fv);
                }

                // precondition of the action: positives are regressed, the rest
                // is kept as a condition (same as the ground achievers)
                struct VarSub {
                    int tid;
                    vector<pkey> params;
                };
                vector<VarSub> subs;
                vector<Node> conds;
                map<int, Node>::const_iterator ap = actPre.find(act->getId());
                if (ap != actPre.end()) {
                    vector<Node> lits;
                    flattenLiterals(ap->second, &lits);
                    for (size_t l = 0; l < lits.size(); l++) {
                        Node ln = renameNode(lits[l], ren);
                        if (!ln.list || ln.kids.empty() || ln.kids[0].list) {
                            conds.push_back(ln);
                            continue;
                        }
                        if (!isPositiveAtom(ln)) {
                            conds.push_back(ln);
                            continue;
                        }
                        string pn = head(ln);
                        ldictionaryit pit = SearchDictionary(&dom->ldictionary, pn.c_str());
                        if (pit == dom->ldictionary.end()) {
                            conds.push_back(ln);
                            continue;
                        }
                        int subpid = pit->second;
                        int subarity = (int) ln.kids.size() - 1;
                        bool simple = true, allConst = true;
                        for (size_t a = 1; a < ln.kids.size(); a++) {
                            if (ln.kids[a].list) {
                                simple = false;
                                break;
                            }
                            if (isVariableName(ln.kids[a].atom)) {
                                allConst = false;
                                if (!gsc.vars.count(ln.kids[a].atom)) {
                                    simple = false;
                                    break;
                                }
                            }
                        }
                        if (!simple) {
                            conds.push_back(ln);
                            continue;
                        }
                        if (allConst) {
                            int sub = achieverFor(ln, chain, depth + 1);
                            if (sub > 0) {
                                VarSub vs;
                                vs.tid = sub;
                                subs.push_back(vs);
                            }
                            else
                                conds.push_back(ln);
                        }
                        else {
                            vector<pkey> hp;
                            for (size_t a = 1; a < ln.kids.size(); a++) {
                                if (isVariableName(ln.kids[a].atom))
                                    hp.push_back(gsc.vars[ln.kids[a].atom]);
                                else
                                    hp.push_back(constant(ln.kids[a].atom));
                            }
                            int sub = varAchieverFor(subpid, pn, subarity, chain, depth + 1);
                            if (sub > 0) {
                                VarSub vs;
                                vs.tid = sub;
                                vs.params = hp;
                                subs.push_back(vs);
                            }
                            else
                                conds.push_back(ln);
                        }
                    }
                }
                if (!samePairs.empty())
                    ensureSamePredicate();
                for (size_t sp = 0; sp < samePairs.size(); sp++) {
                    Node eq = sexp::list();
                    eq.kids.push_back(sexp::atom("same"));
                    eq.kids.push_back(sexp::atom(samePairs[sp].first));
                    eq.kids.push_back(sexp::atom(samePairs[sp].second));
                    conds.push_back(eq);
                }

                Goal * pre = 0;
                if (!conds.empty()) {
                    Node all = sexp::list();
                    all.kids.push_back(sexp::atom("and"));
                    for (size_t c = 0; c < conds.size(); c++)
                        all.kids.push_back(conds[c]);
                    pre = goal(all, &gsc);
                }

                TaskNetwork * tnw = new TaskNetwork(engine);
                vector<int> idx;
                for (size_t s = 0; s < subs.size(); s++) {
                    TaskHeader * sh = new TaskHeader(engine, subs[s].tid,
                        newMetaTH(achieverName.count(subs[s].tid)
                                      ? achieverName[subs[s].tid] : "subgoal"));
                    for (size_t q = 0; q < subs[s].params.size(); q++)
                        sh->addParameter(subs[s].params[q]);
                    idx.push_back(tnw->addTask(sh));
                }
                TaskHeader * ah =
                    new TaskHeader(engine, act->getId(), newMetaTH(act->getName()));
                for (keylistcit p = act->parametersBegin(); p != act->parametersEnd(); p++) {
                    if (!tt->isVariable(*p))
                        continue;
                    string an = tt->getVariable(*p)->getName();
                    map<string, pkey>::const_iterator vmm = varMap.find(an);
                    if (vmm != varMap.end())
                        ah->addParameter(vmm->second);
                }
                int aidx = tnw->addTask(ah);
                for (size_t s = 0; s < idx.size(); s++)
                    tnw->link(idx[s], aidx); // subgoals before the action
                tnw->fixTaskNetwork();

                // the task parameters and the action locals are bound with the
                // type guards, as every other method of the frontend
                vector<pkey> guardVars = base;
                for (size_t l = 0; l < locals.size(); l++)
                    guardVars.push_back(locals[l]);
                set<int> noSkip;
                addTypeGuards(&pre, tnw, guardVars, noSkip);

                meth->setPrecondition(pre);
                meth->setTaskNetwork(tnw);
                ct->addMethod(meth);
            }
        }

        chain->erase(key);
        dom->addTask(ct);
        return tid;
    }

    /// Body of an `exists`: only a positive conjunction of atoms whose terms are
    /// the quantified variables or constants. Anything else is an error.
    bool compileExistsBody(const Node & f, Scope * sc, set<string> * chain,
                           vector<GoalPart> * parts) {
        if (!f.list || f.kids.empty() || f.kids[0].list) {
            goalUnsupported("formula mal formada en :exists", f);
            return false;
        }
        string h = head(f);
        if (h == "and") {
            for (size_t i = 1; i < f.kids.size(); i++)
                if (!compileExistsBody(f.kids[i], sc, chain, parts))
                    return false;
            return true;
        }
        if (h == "or" || h == "not" || h == "=" || h == "exists" || h == "forall" ||
            h == "imply" || h == "<" || h == "<=" || h == ">" || h == ">=" ||
            h == "!=" || h == "<>") {
            goalUnsupported("solo se soporta una conjuncion de atomos positivos en :exists", f);
            return false;
        }
        string pn = h;
        ldictionaryit pit = SearchDictionary(&dom->ldictionary, pn.c_str());
        if (pit == dom->ldictionary.end()) {
            diag->error("predicado no declarado en el :goal: `" + pn + "'");
            return false;
        }
        int pid = pit->second;
        int arity = (int) f.kids.size() - 1;
        bool allConst = true;
        vector<pkey> hp;
        for (size_t a = 1; a < f.kids.size(); a++) {
            const Node & arg = f.kids[a];
            if (arg.list) {
                goalUnsupported("termino no simple en :exists", f);
                return false;
            }
            if (isVariableName(arg.atom)) {
                allConst = false;
                map<string, pkey>::const_iterator it = sc->vars.find(arg.atom);
                if (it == sc->vars.end()) {
                    diag->error("variable no ligada en el :goal: `" + arg.atom + "'");
                    return false;
                }
                hp.push_back(it->second);
            }
            else
                hp.push_back(constant(arg.atom));
        }
        if (allConst) {
            int sub = achieverFor(f, chain, 0);
            if (sub < 0) {
                diag->error("no se pudo compilar el objetivo " + sexp::dump(f));
                return false;
            }
            parts->push_back(GoalPart(sub));
        }
        else {
            int sub = varAchieverFor(pid, pn, arity, chain, 1);
            if (sub < 0) {
                diag->error("no se pudo compilar el objetivo " + sexp::dump(f));
                return false;
            }
            parts->push_back(GoalPart(sub, hp));
        }
        return true;
    }

    /**
     * Compiles a goal formula of the richer language:
     *  - `and`: its children, in order;
     *  - `or`: `__goal_or_<k>`, one method per disjunct (empty precondition,
     *    subtasks = the network of that disjunct);
     *  - `exists (?x - T)`: `__goal_exists_<k>` with one typed parameter per
     *    quantified variable (its header carries fresh variables, the type
     *    guards of its only method bind the witness) and the positive
     *    conjunction of its body as subtasks;
     *  - `(not atom)` and `(= a b)` / `(not (= a b))`: check tasks;
     *  - ground positive atoms: `__goal_<k>_<pred>` (the regression of
     *    `achieverFor`).
     * Anything outside this language is an error (never dropped).
     */
    bool compileFormula(const Node & f, set<string> * chain, vector<GoalPart> * out) {
        if (!f.list || f.kids.empty() || f.kids[0].list) {
            goalUnsupported("formula mal formada", f);
            return false;
        }
        string h = head(f);
        if (h == "and") {
            for (size_t i = 1; i < f.kids.size(); i++)
                if (!compileFormula(f.kids[i], chain, out))
                    return false;
            return true;
        }
        if (h == "or") {
            if (f.kids.size() < 2) {
                goalUnsupported("or sin disyuntos", f);
                return false;
            }
            vector<vector<GoalPart> > disj;
            for (size_t i = 1; i < f.kids.size(); i++) {
                if (formulaHasCheck(f.kids[i])) {
                    goalUnsupported("negacion o igualdad dentro de :or", f.kids[i]);
                    return false;
                }
                vector<GoalPart> dp;
                if (!compileFormula(f.kids[i], chain, &dp))
                    return false;
                for (size_t q = 0; q < dp.size(); q++)
                    if (dp[q].check) {
                        goalUnsupported("negacion o igualdad dentro de :or", f.kids[i]);
                        return false;
                    }
                disj.push_back(dp);
            }

            ostringstream tnss;
            tnss << "__goal_or_" << goalSynthCounter++;
            string tname = tnss.str();
            int tid = nameId(tname);
            CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
            for (size_t i = 0; i < disj.size(); i++) {
                ostringstream mn;
                mn << "m_" << tname << "_" << i;
                Method * m = new Method(engine, newMeta(mn.str()), ct);
                m->setPrecondition(0);
                m->setTaskNetwork(goalNetwork(disj[i], false));
                ct->addMethod(m);
            }
            dom->addTask(ct);
            achieverName[tid] = tname;
            out->push_back(GoalPart(tid));
            return true;
        }
        if (h == "exists") {
            if (f.kids.size() != 3 || !f.kids[1].list) {
                goalUnsupported("exists mal formado", f);
                return false;
            }
            vector<TypedItem> vs = typedPairs(f.kids[1].kids, 0);
            if (vs.empty()) {
                goalUnsupported("exists sin variables", f);
                return false;
            }
            for (size_t i = 0; i < vs.size(); i++) {
                // the witness is bound by the type_member_<T> guard, and the
                // frontend only generates those facts for named types
                if (vs[i].type.empty() || sexp::lower(vs[i].type) == "object") {
                    goalUnsupported("variable de :exists sin tipo concreto", f);
                    return false;
                }
            }
            ostringstream tnss;
            tnss << "__goal_exists_" << goalSynthCounter++;
            string tname = tnss.str();
            int tid = nameId(tname);
            CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
            vector<pkey> ctParams;
            for (size_t i = 0; i < vs.size(); i++) {
                pkey v = makeVar(vs[i].name);
                if (sexp::lower(vs[i].type) != "object") {
                    vector<Type *> ts;
                    Type * t = dom->getModificableType(vs[i].type.c_str());
                    if (t)
                        ts.push_back(t);
                    setTypes(v, ts);
                }
                ct->addParameter(v);
                ctParams.push_back(v);
            }
            Method * mbody = new Method(engine, newMeta("m_body_" + tname), ct);
            KeyList base = *mbody->getParameters();
            if (base.size() != vs.size()) {
                goalUnsupported("exists: parametros del metodo no casan", f);
                return false;
            }
            Scope esc;
            for (size_t i = 0; i < vs.size(); i++)
                esc.vars[vs[i].name] = base[i];
            vector<GoalPart> bodyParts;
            if (!compileExistsBody(f.kids[2], &esc, chain, &bodyParts))
                return false;
            if (bodyParts.empty()) {
                goalUnsupported("exists con cuerpo vacio", f);
                return false;
            }
            TaskNetwork * tnw = goalNetwork(bodyParts, false);
            Goal * pre = 0;
            vector<pkey> noLocals;
            set<int> noSkip;
            addTypeGuards(&pre, tnw, noLocals, noSkip);
            mbody->setPrecondition(pre);
            mbody->setTaskNetwork(tnw);
            ct->addMethod(mbody);
            dom->addTask(ct);
            achieverName[tid] = tname;
            // the header of the exists in its parent network carries a fresh
            // variable per quantified variable: the method guards bind them
            vector<pkey> hparams;
            for (size_t i = 0; i < vs.size(); i++) {
                ostringstream hn;
                hn << "?ew" << goalSynthCounter++ << "_" << i;
                pkey hv = makeVar(hn.str());
                const vector<Type *> * ts = tt->getVariable(ctParams[i])->getTypes();
                if (ts && !ts->empty()) {
                    vector<Type *> copy = *ts;
                    setTypes(hv, copy);
                }
                hparams.push_back(hv);
            }
            out->push_back(GoalPart(tid, hparams));
            return true;
        }
        if (h == "not") {
            if (f.kids.size() != 2 || !f.kids[1].list) {
                goalUnsupported("not mal formado", f);
                return false;
            }
            const Node & c = f.kids[1];
            if (c.kids.empty() || c.kids[0].list) {
                goalUnsupported("not de una formula", f);
                return false;
            }
            string ch = head(c);
            if (ch == "not" || ch == "and" || ch == "or" || ch == "exists" ||
                ch == "forall" || ch == "imply") {
                goalUnsupported("not de una formula booleana no soportado", f);
                return false;
            }
            if (ch == "=" || ch == "!=" || ch == "<>" || ch == "<" || ch == "<=" ||
                ch == ">" || ch == ">=") {
                if (ch != "=" || c.kids.size() != 3 || !isSimpleTerm(c.kids[1]) ||
                    !isSimpleTerm(c.kids[2]) || isNumber(c.kids[1]) ||
                    isNumber(c.kids[2])) {
                    goalUnsupported("comparacion numerica no soportada", f);
                    return false;
                }
            }
            else {
                ldictionaryit pit = SearchDictionary(&dom->ldictionary, ch.c_str());
                if (pit == dom->ldictionary.end()) {
                    diag->error("predicado no declarado en el :goal: `" + ch + "'");
                    return false;
                }
                for (size_t a = 1; a < c.kids.size(); a++) {
                    if (!isSimpleTerm(c.kids[a])) {
                        goalUnsupported("literal negado no soportado", f);
                        return false;
                    }
                }
            }
            int tid = makeCheckTask(f);
            if (tid < 0)
                return false;
            out->push_back(GoalPart(tid, vector<pkey>(), true));
            return true;
        }
        if (h == "=" || h == "!=" || h == "<>" || h == "<" || h == "<=" ||
            h == ">" || h == ">=") {
            if (h != "=" || f.kids.size() != 3 || !isSimpleTerm(f.kids[1]) ||
                !isSimpleTerm(f.kids[2]) || isNumber(f.kids[1]) || isNumber(f.kids[2])) {
                goalUnsupported("comparacion numerica no soportada", f);
                return false;
            }
            int tid = makeCheckTask(f);
            if (tid < 0)
                return false;
            out->push_back(GoalPart(tid, vector<pkey>(), true));
            return true;
        }
        if (h == "same") {
            int tid = makeCheckTask(f);
            if (tid < 0)
                return false;
            out->push_back(GoalPart(tid, vector<pkey>(), true));
            return true;
        }
        if (h == "forall" || h == "imply") {
            goalUnsupported(h + " no soportado", f);
            return false;
        }
        // a positive ground atom
        ldictionaryit pit = SearchDictionary(&dom->ldictionary, h.c_str());
        if (pit == dom->ldictionary.end()) {
            diag->error("predicado no declarado en el :goal: `" + h + "'");
            return false;
        }
        for (size_t a = 1; a < f.kids.size(); a++) {
            if (!isSimpleTerm(f.kids[a])) {
                goalUnsupported("atomo con variable libre o termino compuesto", f);
                return false;
            }
        }
        int tid = achieverFor(f, chain, 0);
        if (tid < 0) {
            diag->error("no se pudo compilar el objetivo " + sexp::dump(f));
            return false;
        }
        out->push_back(GoalPart(tid));
        return true;
    }

    /// Compiles the whole `:goal` into a task network. Plain positive
    /// conjunctive goals keep the historical parallel network and task names;
    /// the richer language is compiled to the synthetic tasks above and chained
    /// when it has checks. Any part outside the language is an error.
    TaskNetwork * compileGoal(const Node & goalNode) {
        int errorsBefore = diag->errors;
        vector<Node> lits;
        flattenLiterals(goalNode, &lits);
        if (lits.empty()) {
            diag->error("el :goal no contiene literales planificables");
            return 0;
        }
        bool plain = true;
        for (size_t i = 0; i < lits.size(); i++)
            if (!isPositiveAtom(lits[i])) {
                plain = false;
                break;
            }
        if (plain) {
            TaskNetwork * net = new TaskNetwork(engine);
            vector<int> heads;
            set<string> chain;
            for (size_t i = 0; i < lits.size(); i++) {
                const Node & lit = lits[i];
                int tid = achieverFor(lit, &chain, 0);
                if (tid < 0) {
                    diag->error("no se pudo compilar el objetivo " + sexp::dump(lit));
                    continue;
                }
                heads.push_back(net->addTask(
                    new TaskHeader(engine, tid, newMetaTH(achieverName.count(tid)
                                                         ? achieverName[tid] : "goal"))));
            }
            if (heads.empty()) {
                delete net;
                return 0;
            }
            net->fixTaskNetwork();
            return net;
        }
        goalNeedsOrder = formulaHasCheck(goalNode);
        vector<GoalPart> parts;
        set<string> chain;
        if (!compileFormula(goalNode, &chain, &parts))
            return 0;
        if (parts.empty() || diag->errors > errorsBefore)
            return 0;
        return goalNetwork(parts, goalNeedsOrder);
    }

    /**
     * Adds to `net` the inline task that checks the problem's `(:goal F)` in
     * parallel with the network. HDDL allows a problem to state both `:htn`
     * and `:goal`: the goal is not an achievement network but an inline
     * primitive with `F` as precondition and no effect, sibling of the `:htn`
     * tasks, so the engine tries the expansion orders and the check holds at
     * the end (the same encoding the HPDL translation uses).
     */
    void addGoalInline(TaskNetwork * net, const Node & goalNode) {
        Scope sc;
        Goal * g = goal(goalNode, &sc);
        if (!g)
            return;
        int id = nameId(":inline");
        PrimitiveTask * t = new PrimitiveTask(engine, id, newMeta(":inline"));
        t->setPrecondition(g);
        t->setEffect(0);
        t->setInline();
        net->addTask(t);
        net->fixTaskNetwork();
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

    /// true if the literal is the synthesized `same` (or an object comparison).
    bool isSameLiteral(const Node & n) {
        return n.list && !n.kids.empty() && !n.kids[0].list && n.kids[0].atom == "same";
    }

    /**
     * Declares `(type_member_<type> ?v - object)` and returns its id.
     *
     * The engine binds the local variables of a method only through its
     * precondition (it does not rename them on expansion), so a variable that
     * appears in no literal would be left free and the effect could not be
     * applied. These guards bind it to the constants of its type, which is
     * the same thing pandaPIparser does when flattening HDDL.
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

    // --- method constraints ------------------------------------------------
    /// Conjuncts `extra` to a precondition, flattening a positive top-level `and`.
    Goal * conjoin(Goal * pre, Goal * extra) {
        if (!extra)
            return pre;
        if (!pre)
            return extra;
        // only a positive conjunction can be flattened: a negated `(not (and ...))`
        // must keep its own polarity
        if (pre->isAndGoal() && pre->getPolarity()) {
            ((AndGoal *) pre)->addGoalByRef(extra);
            return pre;
        }
        AndGoal * ag = new AndGoal(engine);
        ag->addGoalByRef(pre);
        ag->addGoalByRef(extra);
        return ag;
    }

    /// Literal `(same ?v c)`: `same` is how this engine states object equality.
    Goal * equalityGoal(const pkey & var, const string & cname) {
        ensureSamePredicate();
        ldictionaryit it = SearchDictionary(&dom->ldictionary, "same");
        LiteralGoal * lg = new LiteralGoal(engine, it->second, newMeta("same"));
        lg->setPolarity(true);
        lg->addParameter(var);
        lg->addParameter(constant(cname));
        return lg;
    }

    /// Literal `(type_member_<type> ?v)`, the guard the engine binds locals with.
    Goal * typeMemberGoal(const pkey & var, const string & tname) {
        int id = typeMemberId(tname);
        LiteralGoal * g = new LiteralGoal(engine, id, newMeta("type_member_" + sanitize(tname)));
        g->setPolarity(true);
        g->addParameter(var);
        return g;
    }

    /**
     * Reports the keyword fields of a section (`key value` pairs from `from`
     * on) that the frontend does not read. Dropping them silently plans over a
     * model the planner never saw: a method `:effect` (the SHOP2 pre-effect),
     * `:causal-links` or a misspelled field.
     */
    void warnUnknownFields(const Node & sec, size_t from, const set<string> & known,
                           const string & where, bool method = false) {
        for (size_t i = from; i + 1 < sec.kids.size(); i++) {
            if (!isKeyword(sec.kids[i]))
                continue;
            const string & key = sec.kids[i].atom;
            if (known.count(key))
                continue;
            if (key == ":causal-links")
                diag->warning(where + ": :causal-links no soportado, se omite");
            else if (method && key == ":effect")
                diag->warning(where + ": efecto de metodo no soportado, se omite: " +
                              sexp::dump(sec.kids[i + 1]));
            else
                diag->warning(where + ": campo desconocido, se omite: " + key + " " +
                              sexp::dump(sec.kids[i + 1]));
        }
    }

    Goal * unsupportedConstraint(const Node & n, const string & where) {
        diag->warning(where + ": restriccion no soportada, se omite: " +
                      sexp::dump(n));
        return 0;
    }

    /// Parses the operands of `(typeof ?v - T)`, `(typeof (?v - T))` and
    /// `(typeof ?v T)`: name of the variable and name of the type.
    bool typeofParts(const Node & n, string * vname, string * tname) const {
        if (n.kids.size() == 4 && !n.kids[1].list && !n.kids[2].list &&
            n.kids[2].atom == "-" && !n.kids[3].list) {
            *vname = n.kids[1].atom;
            *tname = n.kids[3].atom;
            return true;
        }
        vector<TypedItem> vs;
        if (n.kids.size() == 2 && n.kids[1].list)
            vs = typedPairs(n.kids[1].kids, 0);
        else if (n.kids.size() == 3)
            vs = typedPairs(n.kids, 1);
        if (vs.empty() || vs[0].type.empty())
            return false;
        *vname = vs[0].name;
        *tname = vs[0].type;
        return true;
    }

    /**
     * Rewrites an HDDL constraint formula into the goal vocabulary: every
     * `(typeof ?v - T)` becomes the `(type_member_<T> ?v)` atom of the
     * frontend, in any position of the boolean formula. Returns false when a
     * node is outside the boolean constraint language (a conditional effect
     * like `when`, a numeric function, an undeclared predicate, a malformed
     * node...), so the caller can warn and drop it.
     */
    bool rewriteConstraint(const Node & n, Node * out) {
        if (!n.list || n.kids.empty() || n.kids[0].list)
            return false;
        string h = sexp::lower(head(n));
        if (h == "typeof") {
            string vname, tname;
            if (!typeofParts(n, &vname, &tname))
                return false;
            typeMemberId(tname);
            Node r = sexp::list();
            r.kids.push_back(sexp::atom("type_member_" + sanitize(tname)));
            r.kids.push_back(sexp::atom(vname));
            *out = r;
            return true;
        }
        if (h == "and" || h == "or" || h == "not" || h == "imply") {
            // arity: n-ary for and/or, unary for not, binary for imply
            if ((h == "not" && n.kids.size() != 2) || (h == "imply" && n.kids.size() != 3))
                return false;
            Node r = sexp::list();
            r.kids.push_back(sexp::atom(h));
            for (size_t i = 1; i < n.kids.size(); i++) {
                Node c;
                if (!rewriteConstraint(n.kids[i], &c))
                    return false;
                r.kids.push_back(c);
            }
            *out = r;
            return true;
        }
        if (h == "forall" || h == "exists") {
            if (n.kids.size() != 3 || !n.kids[1].list)
                return false;
            Node c;
            if (!rewriteConstraint(n.kids[2], &c))
                return false;
            Node r = sexp::list();
            r.kids.push_back(sexp::atom(h));
            r.kids.push_back(n.kids[1]);
            r.kids.push_back(c);
            *out = r;
            return true;
        }
        if (h == "=" || h == "same" || h == "!=" || h == "<>" || h == "<" ||
            h == "<=" || h == ">" || h == ">=") {
            if (n.kids.size() != 3)
                return false;
            // both simple terms and numeric expressions (a function application
            // or an arithmetic operation) are conditions of the boolean language
            *out = n;
            return true;
        }
        // a predicate atom: it must be declared and have simple arguments
        if (SearchDictionary(&dom->ldictionary, n.kids[0].atom.c_str()) ==
            dom->ldictionary.end())
            return false;
        for (size_t i = 1; i < n.kids.size(); i++)
            if (n.kids[i].list)
                return false;
        *out = n;
        return true;
    }

    /**
     * Goal of a method network's :constraints section, and of the problem's
     * :htn :constraints. HDDL's constraint language is the full boolean goal
     * description: `and`, `or`, `not` of anything, `imply`, `forall`,
     * `exists`, `=`, the comparisons and predicate atoms, plus the
     * HDDL-specific `(typeof ?v - T)`, which becomes `(type_member_<T> ?v)`.
     * pandaPIparser writes the constraints as one more conjunct of the method
     * precondition. Anything outside that language warns and is dropped.
     */
    Goal * constraintGoal(const Node & n, Scope * sc, const string & where) {
        if (!n.list)
            return unsupportedConstraint(n, where);
        if (n.kids.empty())
            return 0;
        string h = sexp::lower(head(n));
        if (h == "and") {
            AndGoal * ag = 0;
            for (size_t i = 1; i < n.kids.size(); i++) {
                Goal * g = constraintGoal(n.kids[i], sc, where);
                if (!g)
                    continue;
                if (!ag)
                    ag = new AndGoal(engine);
                ag->addGoalByRef(g);
            }
            return ag;
        }
        Node r;
        if (!rewriteConstraint(n, &r))
            return unsupportedConstraint(n, where);
        return goal(r, sc);
    }

    /**
     * A problem's `(:htn :tasks ... :constraints C)` is a condition on the
     * initial task network: it must hold when the root network is chosen.
     * Encoded as a synthetic root compound task `hddl_root` whose only method
     * has `C` as precondition and the :htn network as its subtasks; the goal
     * network is then the single task `(hddl_root)`. The `:htn :parameters`
     * are the locals of that method (types and type guards included), so the
     * constraint and the network resolve their variables in the same scope.
     */
    TaskNetwork * constrainedRoot(const Node * constraints,
                                  const map<string, Node> & fields,
                                  Scope * sc, const string & where) {
        // :htn :parameters declare the variables the network and the
        // constraints share
        vector<pkey> params;
        map<string, Node>::const_iterator pit = fields.find(":parameters");
        if (pit != fields.end()) {
            vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
            for (size_t i = 0; i < ps.size(); i++) {
                bool ok = true;
                pkey v = term(sexp::atom(ps[i].name), sc, &ok);
                if (!ok || !tt->isVariable(v))
                    continue;
                if (!ps[i].type.empty() && sexp::lower(ps[i].type) != "object") {
                    vector<Type *> ts;
                    Type * t = dom->getModificableType(ps[i].type.c_str());
                    if (t)
                        ts.push_back(t);
                    setTypes(v, ts);
                }
                params.push_back(v);
            }
        }
        Goal * pre = 0;
        if (constraints) {
            bool empty = constraints->kids.empty() ||
                (sexp::lower(head(*constraints)) == "and" && constraints->kids.size() == 1);
            if (!empty) {
                pre = constraintGoal(*constraints, sc, where);
                if (!pre)
                    return 0;
            }
        }
        TaskNetwork * inner = network(fields, sc);
        // bind the parameters (and the variables that only appear in the
        // network) with the type guards, as every other method local
        set<int> noSkip;
        addTypeGuards(&pre, inner, params, noSkip);
        string tname = "hddl_root";
        while (SearchDictionary(&dom->ldictionary, tname.c_str()) != dom->ldictionary.end())
            tname += "_";
        int tid = nameId(tname);
        CompoundTask * ct = new CompoundTask(engine, tid, newMeta(tname));
        Method * m = new Method(engine, newMeta("m_" + tname), ct);
        m->setPrecondition(pre);
        m->setTaskNetwork(inner);
        ct->addMethod(m);
        dom->addTask(ct);
        TaskNetwork * root = new TaskNetwork(engine);
        TaskHeader * th = new TaskHeader(engine, tid, newMetaTH(tname));
        root->addTask(th);
        root->fixTaskNetwork();
        return root;
    }

    // --- effects ----------------------------------------------------------
    /**
     * Builds an effect literal (or an initial state one). It returns the
     * concrete type to avoid having to cast between bases (`Effect` and `Literal`
     * are different bases of LiteralEffect and a C-cast between them does NOT
     * adjust the pointer: it would read shifted memory).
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

    /// Literal of `:init` (or of the synthesized `same` predicate). A numeric
    /// fact `(= (f args) n)` is the engine `Function` of the grammar's init_el.
    Literal * initialLiteral(const Node & lit, Scope * sc) {
        Node n = lit;
        bool polarity = true;
        if (head(n) == "not" && n.kids.size() == 2) {
            polarity = false;
            n = n.kids[1];
        }
        if (head(n) == "=" && n.kids.size() == 3 && n.kids[1].list)
            return numericInitial(n, sc);
        return makeLiteral(n, sc, polarity);
    }

    /**
     * Timed initial literal of `:init`, the grammar's `init_el` rules:
     *   (at <number> L)                -> literal with `setTime(FluentNumber(t))`
     *   (between t1 and t2 [and every g] L) -> TimeLineLiteralEffect with interval
     * The literal `at` of the domain (`(at package-0 city-loc-1)`) is not one
     * of them: its second argument is a term and its third a term, not a number
     * and a list.
     */
    bool timedInitialLiteral(const Node & n, Scope * sc, Literal ** out) {
        *out = 0;
        if (!n.list || n.kids.size() < 3 || n.kids[0].list)
            return false;
        string h = head(n);
        if (h == "at") {
            if (n.kids.size() != 3 || !isNumber(n.kids[1]) || !n.kids[2].list)
                return false;
            Literal * l = initialLiteral(n.kids[2], sc);
            if (l) {
                LiteralEffect * le = dynamic_cast<LiteralEffect *>(l);
                if (!le) {
                    diag->error("literal inicial temporal no soportado: " + sexp::dump(n));
                    delete l;
                    return true;
                }
                le->setTime(new FluentNumber(engine, atof(n.kids[1].atom.c_str())));
                dom->addRequirement(":durative-actions");
                *out = le;
            }
            return true;
        }
        if (h == "between") {
            // (between t1 and t2 [and every g] L)
            size_t i = 1;
            if (n.kids.size() < 5 || !isNumber(n.kids[i]) || n.kids[i + 1].list ||
                n.kids[i + 1].atom != "and" || !isNumber(n.kids[i + 2]))
                return false;
            int t1 = atoi(n.kids[i].atom.c_str());
            int t2 = atoi(n.kids[i + 2].atom.c_str());
            i += 3;
            int gap = 0;
            if (i + 2 < n.kids.size() && !n.kids[i].list && n.kids[i].atom == "and") {
                if (n.kids[i + 1].list || n.kids[i + 1].atom != "every" ||
                    !isNumber(n.kids[i + 2]))
                    return false;
                gap = atoi(n.kids[i + 2].atom.c_str());
                i += 3;
            }
            if (i + 1 != n.kids.size() || !n.kids[i].list)
                return false;
            Literal * l = initialLiteral(n.kids[i], sc);
            if (l) {
                LiteralEffect * le = dynamic_cast<LiteralEffect *>(l);
                if (!le) {
                    diag->error("literal inicial temporal no soportado: " + sexp::dump(n));
                    delete l;
                    return true;
                }
                TimeLineLiteralEffect * tl = new TimeLineLiteralEffect(
                    engine, le->getId(), le->getMetaId(), le->getParameters(),
                    le->getPolarity());
                delete le;
                tl->setInterval(t1, t2);
                tl->setGap(gap);
                dom->addRequirement(":durative-actions");
                *out = tl;
            }
            return true;
        }
        return false;
    }

    /// Numeric initial fact `(= (fuel-left v1) 10)` of a problem's `:init`.
    Literal * numericInitial(const Node & n, Scope * sc) {
        if (n.kids.size() != 3 || !n.kids[1].list || !isNumber(n.kids[2])) {
            diag->error("se esperaba (= (funcion ...) numero): " + sexp::dump(n));
            return 0;
        }
        int id = -1;
        string name;
        vector<pkey> params;
        if (!applicationParts(n.kids[1], sc, &id, &name, &params))
            return 0;
        Function * f = new Function(engine, id, newMeta(name), false, 0);
        for (size_t i = 0; i < params.size(); i++)
            f->addParameter(params[i]);
        f->setValue(atof(n.kids[2].atom.c_str()));
        return f;
    }

    /// `(increase|decrease|assign|scale-up|scale-down (f args) exp)` effect.
    Effect * numericEffect(const Node & n, Scope * sc, FOperation op) {
        if (n.kids.size() != 3) {
            diag->error("efecto numerico mal formado: " + sexp::dump(n));
            return 0;
        }
        FluentLiteral * fl = fluentLiteral(n.kids[1], sc);
        if (!fl)
            return 0;
        Evaluable * exp = evaluable(n.kids[2], sc);
        if (!exp) {
            delete fl;
            return 0;
        }
        return new FluentEffect(engine, op, fl, exp);
    }

    Effect * effect(const Node & n, Scope * sc) {
        if (!n.list)
            return 0;
        string h = head(n);
        if (n.kids.empty())
            return 0;
        // numeric effects: (increase|decrease|assign|scale-up|scale-down (f ...) exp)
        string hl = sexp::lower(h);
        if (hl == "increase" || hl == "decrease" || hl == "assign" || hl == "scale-up" ||
            hl == "scale-down") {
            FOperation op = FASSIGN;
            if (hl == "increase")
                op = FINCREASE;
            else if (hl == "decrease")
                op = FDECREASE;
            else if (hl == "scale-up")
                op = FSCALEUP;
            else if (hl == "scale-down")
                op = FSCALEDOWN;
            return numericEffect(n, sc, op);
        }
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
            if (!conditionalEffects && !warnedWhen) {
                warnedWhen = true;
                diag->warning("uso de :when sin declarar :conditional-effects");
            }
            if (n.kids.size() != 3)
                return 0;
            // the condition is a goal in the action/method variable scope (the
            // same one the precondition uses); the body is another effect
            Goal * cond = goal(n.kids[1], sc);
            Effect * body = effect(n.kids[2], sc);
            if (!cond || !body)
                return 0;
            return new WhenEffect(engine, cond, body);
        }
        if (h == "forall") {
            if (!conditionalEffects && !warnedForall) {
                warnedForall = true;
                diag->warning("uso de :forall en efecto sin declarar :conditional-effects");
            }
            if (n.kids.size() != 3 || !n.kids[1].list)
                return 0;
            // the quantified variables live in the body effect only
            ForallEffect * fe = new ForallEffect(engine);
            quantifiedVariables(n.kids[1], sc, fe);
            Effect * body = effect(n.kids[2], sc);
            if (!body) {
                delete fe;
                return 0;
            }
            fe->setEffect(body);
            return fe;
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

    // --- durative actions -------------------------------------------------
    /// One `sdur_constraint` of the grammar: `(= ?duration e)`, `(<= ...)`,
    /// `(>= ...)`, `(< ...)` or `(> ...)`. The variable is `?duration` and,
    /// as in the grammar's `simple_duration_constraint`, also `?start` and
    /// `?end` (the STARTVAR/ENDVAR tokens).
    bool durationConstraint(const Node & n, Scope * sc, TCTR * out) {
        // (= ?duration e), (<= ...), (>= ...), (< ...), (> ...): the operator,
        // the duration variable and one fluent_exp
        if (!n.list || n.kids.size() != 3 || n.kids[0].list || n.kids[1].list) {
            diag->error("restriccion de duracion mal formada: " + sexp::dump(n));
            return false;
        }
        string op = n.kids[0].atom;
        int cmp = op == "=" ? 0 : op == "<=" ? 1 : op == ">=" ? 2 : op == "<" ? 3 : op == ">" ? 4 : -1;
        if (cmp < 0) {
            diag->error("operador de duracion desconocido: " + sexp::dump(n));
            return false;
        }
        string var = n.kids[1].atom;
        TComparator tc;
        if (var == "?duration") {
            static const TComparator durs[] = { EQ_DUR, LEQ_DUR, GEQ_DUR, LESS_DUR, GRE_DUR };
            tc = durs[cmp];
        }
        else if (var == "?start") {
            static const TComparator starts[] = { EQ_START, LEQ_START, GEQ_START, LESS_START,
                                                  GRE_START };
            tc = starts[cmp];
        }
        else if (var == "?end") {
            static const TComparator ends[] = { EQ_END, LEQ_END, GEQ_END, LESS_END, GRE_END };
            tc = ends[cmp];
        }
        else {
            diag->error("variable de duracion desconocida: " + sexp::dump(n));
            return false;
        }
        Evaluable * e = evaluable(n.kids[2], sc);
        if (!e)
            return false;
        *out = make_pair(tc, e);
        return true;
    }

    /// `:duration` of a durative action: the grammar's `pduration_constraints`,
    /// one `sdur_constraint`, `(and sdur_constraint_list)` or `()` (empty).
    vector<TCTR> * durationConstraints(const Node & n, Scope * sc) {
        vector<TCTR> * v = new vector<TCTR>;
        if (!n.list) {
            diag->error("duracion mal formada: " + sexp::dump(n));
            delete v;
            return 0;
        }
        if (n.kids.empty())
            return v;
        if (head(n) == "and") {
            for (size_t k = 1; k < n.kids.size(); k++) {
                TCTR c;
                if (!durationConstraint(n.kids[k], sc, &c)) {
                    delete v;
                    return 0;
                }
                v->push_back(c);
            }
            return v;
        }
        TCTR c;
        if (!durationConstraint(n, sc, &c)) {
            delete v;
            return 0;
        }
        v->push_back(c);
        return v;
    }

    /// `start`, `end` or a number as the `FluentNumber` the grammar's
    /// `time_point` builds (ATSTART/ATEND or the value); 0 if it is none.
    Evaluable * pointName(const Node & v) {
        if (v.list)
            return 0;
        if (v.atom == "start")
            return new FluentNumber(engine, (double) ATSTART);
        if (v.atom == "end")
            return new FluentNumber(engine, (double) ATEND);
        if (isNumber(v))
            return new FluentNumber(engine, atof(v.atom.c_str()));
        return 0;
    }

    /**
     * Reads the time point at `kids[*i]` (advancing `*i` past it):
     * `at start`, `at end`, `at <number>` or a bare number. In the HPDL grammar
     * `at start` is one lexer token; in an S expression it is two atoms.
     */
    bool timePointAt(const vector<Node> & kids, size_t * i, Evaluable ** out) {
        if (*i >= kids.size())
            return false;
        const Node & k = kids[*i];
        if (!k.list && k.atom == "at") {
            if (*i + 1 >= kids.size() || kids[*i + 1].list)
                return false;
            const Node & v = kids[*i + 1];
            if (out) {
                *out = pointName(v);
                if (!*out)
                    return false;
            }
            else if (v.atom != "start" && v.atom != "end" && !isNumber(v)) {
                return false;
            }
            *i += 2;
            return true;
        }
        if (isNumber(k)) {
            *i += 1;
            if (out)
                *out = new FluentNumber(engine, atof(k.atom.c_str()));
            return true;
        }
        return false;
    }

    /**
     * True when `n` is one of the timed wrappers of the grammar:
     * `(at start X)`, `(at end X)`, `(at <number> X)`, `(over all X)` and
     * `(between t1 and t2 X)`. A predicate named `at` (the corpus has
     * `(at ?x - locatable ?v - location)`) is not one of them: its second
     * argument is a term, not a list with the time point as its first one.
     */
    bool timedShape(const Node & n) {
        if (!n.list || n.kids.empty() || n.kids[0].list)
            return false;
        const string & h = n.kids[0].atom;
        if (h == "at") {
            if (n.kids.size() != 3 || n.kids[1].list || !n.kids[2].list)
                return false;
            const string & t = n.kids[1].atom;
            return t == "start" || t == "end" || isNumber(n.kids[1]);
        }
        if (h == "over")
            return n.kids.size() == 3 && !n.kids[1].list && n.kids[1].atom == "all" &&
                   n.kids[2].list;
        if (h == "between") {
            if (n.kids.size() < 5)
                return false;
            size_t i = 1;
            if (!timePointAt(n.kids, &i, 0))
                return false;
            if (i >= n.kids.size() || n.kids[i].list || n.kids[i].atom != "and")
                return false;
            i++;
            if (!timePointAt(n.kids, &i, 0))
                return false;
            return i + 1 == n.kids.size() && n.kids[i].list;
        }
        return false;
    }

    /// Parses the time point at `kids[*i]` as the grammar's `time_point`
    /// does: `FluentNumber` with ATSTART/ATEND, or the number itself.
    Evaluable * timePoint(const vector<Node> & kids, size_t * i) {
        Evaluable * e = 0;
        if (!timePointAt(kids, i, &e))
            return 0;
        return e;
    }

    /**
     * Time interval of the timed wrapper `n` and its body goal.
     *
     * Built exactly as the grammar's `time_specifier`/`time_point`:
     *   (at start G)  -> start = FluentNumber(ATSTART), no end
     *   (at end G)    -> start = FluentNumber(ATEND), no end
     *   (at <n> G)    -> start = <n>, no end
     *   (over all G)  -> start = ATSTART, end = ATEND
     *   (between t1 and t2 G) -> start = t1, end = t2
     */
    bool timedParts(const Node & n, TimeInterval ** ti, Node * body) {
        *ti = 0;
        const string & h = n.kids[0].atom;
        if (h == "at") {
            // (at start G) / (at end G) / (at <number> G): the head of the
            // wrapper is the `at` of the time point itself
            Evaluable * t = pointName(n.kids[1]);
            if (!t)
                return false;
            *body = n.kids[2];
            *ti = new TimeInterval(engine);
            (*ti)->setStart(t);
            return true;
        }
        if (h == "over") {
            *body = n.kids[2];
            *ti = new TimeInterval(engine);
            (*ti)->setStart((double) ATSTART);
            (*ti)->setEnd((double) ATEND);
            return true;
        }
        if (h == "between") {
            size_t i = 1;
            Evaluable * t1 = timePoint(n.kids, &i);
            if (!t1)
                return false;
            i++; // the `and`
            Evaluable * t2 = timePoint(n.kids, &i);
            if (!t2) {
                delete t1;
                return false;
            }
            *body = n.kids[i];
            *ti = new TimeInterval(engine);
            (*ti)->setStart(t1);
            (*ti)->setEnd(t2);
            return true;
        }
        return false;
    }

    /**
     * `:condition` of a durative action: the grammar's `goal_def`, a
     * conjunction that may hold `timed_goal`s `(at start G)`, `(at end G)`,
     * `(over all G)` or `(between t1 and t2 G)`, each one the inner goal built
     * by `Builder::goal` with the `TimeInterval` attached (`Goal::setTime`).
     * Timed goals are read here only, not in `Builder::goal`: in a plain
     * `:action` or a method `(at ?a)` stays the predicate it is.
     */
    Goal * durativeCondition(const Node & n, Scope * sc) {
        if (!n.list || n.kids.empty())
            return 0;
        if (head(n) == "and") {
            AndGoal * ag = new AndGoal(engine);
            for (size_t k = 1; k < n.kids.size(); k++) {
                Goal * g = durativeCondition(n.kids[k], sc);
                if (g)
                    ag->addGoalByRef(g);
            }
            return ag;
        }
        if (timedShape(n)) {
            TimeInterval * ti = 0;
            Node body;
            if (!timedParts(n, &ti, &body)) {
                delete ti;
                diag->error("condicion temporal mal formada: " + sexp::dump(n));
                return 0;
            }
            Goal * g = goal(body, sc);
            if (!g) {
                delete ti;
                return 0;
            }
            g->setTime(ti);
            return g;
        }
        return goal(n, sc);
    }

    /**
     * `:effect` of a durative action: `and` of the grammar's `c_effect`s,
     * where `(at start e)`, `(at end e)` and `(at <number> e)` are the
     * `timed_effect` rule: the ordinary literal or numeric effect with its
     * time set (`TimeStamped::setTime`). `(over all ...)` and
     * `(between ...)` are not timed effects in the grammar and are rejected.
     */
    Effect * durativeEffect(const Node & n, Scope * sc) {
        if (!n.list || n.kids.empty())
            return 0;
        if (head(n) == "and") {
            AndEffect * ae = new AndEffect(engine);
            for (size_t k = 1; k < n.kids.size(); k++) {
                Effect * e = durativeEffect(n.kids[k], sc);
                if (e)
                    ae->addEffectByRef(e);
            }
            return ae;
        }
        if (head(n) == "at" && timedShape(n)) {
            Evaluable * t = pointName(n.kids[1]);
            if (!t)
                return 0;
            Effect * e = effect(n.kids[2], sc);
            if (!e) {
                delete t;
                return 0;
            }
            if (LiteralEffect * le = dynamic_cast<LiteralEffect *>(e))
                le->setTime(t);
            else if (FluentEffect * fe = dynamic_cast<FluentEffect *>(e))
                fe->setTime(t);
            else {
                // the grammar's timed_effect is `(time_point p_effect)`: a
                // nested `and`, `when` or `forall` has no time stamp
                delete e;
                delete t;
                diag->error("efecto temporal no soportado: " + sexp::dump(n));
                return 0;
            }
            return e;
        }
        return effect(n, sc);
    }

    // --- task networks ----------------------------------------------------
    struct Subtask {
        string id;
        string label;
        int name;
        vector<pkey> params;
    };

    /**
     * Walks a list of subtasks. `:subtasks (and (id (t ...)) ...)` or the
     * abbreviated form `(t ?x)`.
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

        // abbreviated form: `:subtasks (task ?x ?y)`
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
            // (id (task ...)) versus (task ...)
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

    /// True if `n` is one ordering relation: `(a < b)` or `(< a b)`.
    bool isOrderingRelation(const Node & n) const {
        if (!n.list || n.kids.size() != 3)
            return false;
        if (n.kids[0].list || n.kids[1].list || n.kids[2].list)
            return false;
        return sexp::lower(head(n)) == "<" || n.kids[1].atom == "<";
    }

    pair<string, string> orderingPair(const Node & n) const {
        if (sexp::lower(head(n)) == "<")
            return make_pair(sexp::dump(n.kids[1]), sexp::dump(n.kids[2]));
        return make_pair(sexp::dump(n.kids[0]), sexp::dump(n.kids[2]));
    }

    /**
     * Pairs (before, after) of an `:ordering` section. Accepts the list form
     * `(and (a < b) ...)` and the single relation `(a < b)` or `(< a b)`
     * without `and`, which the HDDL grammar allows directly. Anything that is
     * not a valid relation is reported with a warning instead of dropped.
     */
    vector<pair<string, string> > ordering(const Node * section) {
        vector<pair<string, string> > pairs;
        if (!section)
            return pairs;
        // `:ordering ()` / `:ordering ( )` is an empty order: HDDL 2.1 problems of the
        // corpus write it (`(:htn ... :ordering ( ) :constraints ( ))`), and the
        // absent/empty ordering means "no links", not a malformed one.
        if (section->kids.empty())
            return pairs;
        if (isOrderingRelation(*section)) {
            pairs.push_back(orderingPair(*section));
            return pairs;
        }
        if (sexp::lower(head(*section)) != "and") {
            diag->warning(":ordering con forma desconocida, se omite: " +
                          sexp::dump(*section));
            return pairs;
        }
        for (size_t i = 1; i < section->kids.size(); i++) {
            const Node & it = section->kids[i];
            if (isOrderingRelation(it)) {
                pairs.push_back(orderingPair(it));
                continue;
            }
            if (isKeyword(it))
                continue;
            diag->warning(":ordering con forma desconocida, se omite: " + sexp::dump(it));
        }
        return pairs;
    }

    /// Empty action for methods without subtasks (the engine does not expand an empty network).
    int noopActionId() {
        if (noopId >= 0)
            return noopId;
        noopId = nameId("noop-empty");
        PrimitiveTask * t = new PrimitiveTask(engine, noopId, newMeta("noop-empty"));
        t->setPrecondition(0);
        t->setEffect(0);
        // inline: it must not appear in the plan (it only fills empty networks)
        t->setInline();
        dom->addTask(t);
        return noopId;
    }

    /// Empty network for a method (or network) without subtasks: the engine
    /// does not expand a network with no tasks at all, a task replaced by
    /// nothing would silently vanish from the plan and its successors never
    /// become reachable. It is filled with the inline action `noop-empty`,
    /// the way the HPDL grammar turns `()` into an inline task.
    TaskNetwork * noopNetwork() {
        TaskNetwork * tn = new TaskNetwork(engine);
        TaskHeader * th = new TaskHeader(engine, noopActionId(), newMetaTH("noop-empty"));
        tn->addTask(th);
        tn->fixTaskNetwork();
        return tn;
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
            // no subtasks field at all (e.g. `CleanShakerNull` in barman-bdi)
            return noopNetwork();

        vector<Node> one;
        Node section = sexp::list();
        section.kids.push_back(sexp::atom(":subtasks"));
        for (size_t i = 0; i < it->second.kids.size(); i++)
            section.kids.push_back(it->second.kids[i]);

        vector<Subtask> subs = subtasks(section, sc);

        if (subs.empty()) {
            // method without subtasks: the engine cannot expand an empty network
            return noopNetwork();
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

    /// Types denoted by a type expression: `t` or `(either t1 t2 ...)`.
    void typeExprNames(const Node & t, vector<string> * out) const {
        if (t.list) {
            for (size_t i = 1; i < t.kids.size(); i++)
                typeExprNames(t.kids[i], out);
            return;
        }
        if (t.atom.empty() || sexp::lower(t.atom) == "object")
            return;
        if (find(out->begin(), out->end(), t.atom) == out->end())
            out->push_back(t.atom);
    }

    // --- domain -----------------------------------------------------------
    void buildTypes(const Node * sec, vector<string> * order,
                    map<string, string> * parents) {
        if (!sec)
            return;
        // HDDL/PDDL allows several declarations of the same subtype
        // (`A - B` and `A - C`, or `A - (either B C)`): keep every parent
        map<string, vector<string> > allParents;
        vector<string> pending;
        for (size_t i = 1; i <= sec->kids.size(); i++) {
            bool atEnd = i == sec->kids.size();
            const Node * e = atEnd ? 0 : &sec->kids[i];
            if (!atEnd && !e->list && e->atom == "-") {
                if (i + 1 < sec->kids.size()) {
                    vector<string> pars;
                    typeExprNames(sec->kids[i + 1], &pars);
                    if (pars.empty())
                        pars.push_back("object");
                    for (size_t k = 0; k < pending.size(); k++) {
                        if (sexp::lower(pending[k]) == "object")
                            continue;
                        if (find(order->begin(), order->end(), pending[k]) == order->end()) {
                            type(pending[k]);
                            order->push_back(pending[k]);
                        }
                        vector<string> & ps = allParents[pending[k]];
                        for (size_t p = 0; p < pars.size(); p++)
                            if (find(ps.begin(), ps.end(), pars[p]) == ps.end())
                                ps.push_back(pars[p]);
                        // DomainInfo keeps one parent per type for the legacy table
                        if (!parents->count(pending[k]))
                            (*parents)[pending[k]] = pars[0];
                    }
                    pending.clear();
                    i++;
                }
                continue;
            }
            if (atEnd)
                break;
            if (!e->list)
                pending.push_back(e->atom);
        }
        for (size_t k = 0; k < pending.size(); k++) {
            if (sexp::lower(pending[k]) == "object")
                continue;
            if (find(order->begin(), order->end(), pending[k]) == order->end()) {
                type(pending[k]);
                order->push_back(pending[k]);
            }
            allParents[pending[k]].push_back("object");
            if (!parents->count(pending[k]))
                (*parents)[pending[k]] = "object";
        }
        // supertypes mentioned but not declared
        for (size_t i = 0; i < order->size(); i++) {
            const vector<string> & ps = allParents[(*order)[i]];
            for (size_t k = 0; k < ps.size(); k++) {
                const string & p = ps[k];
                if (sexp::lower(p) == "object")
                    continue;
                if (find(order->begin(), order->end(), p) == order->end()) {
                    type(p);
                    order->push_back(p);
                }
            }
        }
        for (size_t i = 0; i < order->size(); i++) {
            const vector<string> & ps = allParents[(*order)[i]];
            for (size_t k = 0; k < ps.size(); k++) {
                if (sexp::lower(ps[k]) == "object")
                    continue;
                Type * sub = dom->getModificableType((*order)[i].c_str());
                Type * sup = dom->getModificableType(ps[k].c_str());
                if (sub && sup && sub != sup)
                    dom->setSuperType(sub, sup);
            }
        }
        // inheritance table: used by the unifications with types (isSubType)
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

    /**
     * `(:functions (fuel) (level ?x - thing) ...)`: the `functions_def` of the
     * HPDL grammar. A function is declared as a `PyDefFunction` (the same
     * object the grammar builds, it also compiles without Python), with its
     * typed parameters and the type of its value (`- number` by default, `-`
     * followed by a type or `(either ...)` is honoured), inserted in the same
     * `ldictionary`/literal table. As in the grammar, a second definition with
     * the same name and arity is a `Conflicting function definition`.
     */
    void buildFunctions(const vector<const Node *> & sections) {
        for (size_t s = 0; s < sections.size(); s++) {
            const Node & sec = *sections[s];
            for (size_t i = 1; i < sec.kids.size(); i++) {
                const Node & f = sec.kids[i];
                if (!f.list || f.kids.empty() || f.kids[0].list)
                    continue;
                string name = f.kids[0].atom;
                int id = nameId(name);
                PyDefFunction * fn = new PyDefFunction(engine, id, newMeta(name));
                // `(f ?x ?y - t)` or `(f ?x ?y - t) - number`
                vector<Type *> valueTypes;
                if (i + 1 < sec.kids.size() && !sec.kids[i + 1].list &&
                    sec.kids[i + 1].atom == "-") {
                    if (i + 2 < sec.kids.size())
                        collectTypes(sec.kids[i + 2], &valueTypes);
                    i += 2;
                }
                vector<TypedParam> params = typedParams(f.kids, 1);
                for (size_t k = 0; k < params.size(); k++) {
                    pkey v = makeVar(params[k].name);
                    setTypes(v, params[k].types);
                    fn->addParameter(v);
                }
                // duplicate check of the grammar: same name and arity
                bool duplicated = false;
                LiteralTableRange r = dom->getLiteralRange(id);
                for (literaltablecit it = r.first; it != r.second && !duplicated; ++it)
                    if ((*it).second->sizep() == fn->sizep())
                        duplicated = true;
                if (duplicated) {
                    diag->error("Conflicting function definition `" + name + "'.");
                    delete fn;
                    continue;
                }
                dom->addLiteral(fn);
                if (valueTypes.empty()) {
                    Type * number = dom->getModificableType("number");
                    if (number)
                        valueTypes.push_back(number);
                }
                if (!valueTypes.empty())
                    fn->addTypes(&valueTypes);
            }
        }
    }

    /**
     * `(:derived (q ?x - thing) <goal>)`: the `derived_formula_skeleton` /
     * `derived_body` of the HPDL grammar. The head must name a predicate
     * declared in `:predicates` (an undeclared one is an error, like
     * `literalGoal`), its variables are the typed parameters of the `Axiom`
     * and the body is a goal built in their scope, so the body resolves `?x`
     * to the parameter of the head. The axiom is keyed by the predicate id,
     * which is what `LiteralGoal::getUnifiers` looks up in the axiom table.
     */
    void buildDerived(const vector<const Node *> & sections) {
        for (size_t s = 0; s < sections.size(); s++) {
            const Node & sec = *sections[s];
            if (sec.kids.size() < 3) {
                diag->error(":derived mal formado: " + sexp::dump(sec));
                continue;
            }
            const Node & headNode = sec.kids[1];
            if (!headNode.list || headNode.kids.empty() || headNode.kids[0].list) {
                diag->error(":derived sin cabecera de predicado: " + sexp::dump(sec));
                continue;
            }
            string name = headNode.kids[0].atom;
            ldictionaryit it = SearchDictionary(&dom->ldictionary, name.c_str());
            if (it == dom->ldictionary.end()) {
                diag->error("predicado no declarado: `" + name + "'");
                continue;
            }
            int id = it->second;
            vector<TypedParam> params = typedParams(headNode.kids, 1);
            Axiom * a = new Axiom(engine, id, newMeta(name));
            Scope sc;
            for (size_t k = 0; k < params.size(); k++) {
                pkey v = makeVar(params[k].name);
                setTypes(v, params[k].types);
                a->addParameter(v);
                sc.vars[params[k].name] = v;
            }
            // the same check as the grammar's derived_formula_skeleton: some
            // declared predicate of that name must unify with the head
            bool matches = false;
            LiteralTableRange r = dom->getLiteralRange(id);
            for (literaltablecit i = r.first; i != r.second && !matches; ++i) {
                if ((*i).second->isFunction() || (*i).second->sizep() != a->sizep())
                    continue;
                Unifier u(engine);
                if (unify3(a->getParameters(), (*i).second->getParameters(), &u))
                    matches = true;
            }
            if (!matches) {
                diag->error("(1) No matching predicate for `" + sexp::dump(headNode) + "'.");
                delete a;
                continue;
            }
            Goal * body = goal(sec.kids[2], &sc);
            if (!body) {
                delete a;
                continue;
            }
            a->setGoal(body);
            dom->addAxiom(a);
        }
    }

    /// Type declaration for constants/objects: registers the inverse
    /// references used by forall/exists.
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
            // groups the consecutive ones sharing a type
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

    /**
     * `:action` and `:durative-action`, both as a `PrimitiveTask` of the same
     * kind (the grammar's `durative_action_def` builds the same object, plus
     * the duration constraints). A durative action differs in three fields:
     *   - `:duration` -> `setTConstraints` (`sdur_constraint` list);
     *   - `:condition` -> `setPrecondition` with the timed subgoals
     *     (`at start`, `at end`, `over all`, `between`);
     *   - `:effect` -> `setEffect` with timed effects.
     * A durative action also makes the domain temporal: the engine
     * only knows through `Domain::isTimed()`, which requires
     * `:durative-actions` in the requirements (`Domain::addRequirement`).
     */
    void buildActions(const vector<Node> & body) {
        const char * keys[] = { ":action", ":durative-action", 0 };
        for (int k = 0; keys[k]; k++) {
            bool durative = string(keys[k]) == ":durative-action";
            vector<const Node *> acts = findSections(body, keys[k]);
            for (size_t a = 0; a < acts.size(); a++) {
                const Node & sec = *acts[a];
                string name = sec.kids.size() > 1 ? sec.kids[1].atom : "";
                map<string, Node> f = fieldsOf(sec, 2);
                warnUnknownFields(sec, 2, durative ? durativeActionFields() : actionFields(),
                                  string(durative ? "accion durativa " : "accion ") + name);
                int id = nameId(name);
                PrimitiveTask * task = new PrimitiveTask(engine, id, newMeta(name));
                if (durative)
                    dom->addRequirement(":durative-actions");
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
                if (durative) {
                    map<string, Node>::const_iterator d = f.find(":duration");
                    if (d != f.end()) {
                        vector<TCTR> * tc = durationConstraints(d->second, &sc);
                        if (tc)
                            task->setTConstraints(tc);
                    }
                    map<string, Node>::const_iterator c = f.find(":condition");
                    if (c != f.end()) {
                        actPre[id] = c->second;
                        task->setPrecondition(durativeCondition(c->second, &sc));
                    }
                    map<string, Node>::const_iterator e = f.find(":effect");
                    task->setEffect(e == f.end() ? 0 : durativeEffect(e->second, &sc));
                }
                else {
                    map<string, Node>::const_iterator g = f.find(":precondition");
                    if (g != f.end()) {
                        actPre[id] = g->second;
                        task->setPrecondition(goal(g->second, &sc));
                    }
                    g = f.find(":effect");
                    task->setEffect(g == f.end() ? 0 : effect(g->second, &sc));
                }
                dom->addTask(task);
            }
        }
    }

    void buildTasks(const vector<Node> & body) {
        // 1) headers and parameters
        map<string, CompoundTask *> tasks;
        // declared parameter names of each task: a method parameter naming one
        // of them refers to that task parameter even if the :task head carries
        // a constant instead of the variable
        map<string, vector<string> > taskParamNames;
        vector<const Node *> decls = findSections(body, ":task");
        for (size_t i = 0; i < decls.size(); i++) {
            const Node & sec = *decls[i];
            string name = sec.kids.size() > 1 ? sec.kids[1].atom : "";
            if (tasks.count(name))
                continue;
            // a primitive action with the same name is a domain error
            CompoundTask * ct = new CompoundTask(engine, nameId(name), newMeta(name));
            map<string, Node> f = fieldsOf(sec, 2);
            warnUnknownFields(sec, 2, taskFields(), "tarea " + name);
            vector<string> pnames;
            map<string, Node>::const_iterator pit = f.find(":parameters");
            if (pit != f.end()) {
                vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
                for (size_t k = 0; k < ps.size(); k++) {
                    pkey v = makeVar(ps[k].name);
                    pnames.push_back(ps[k].name);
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
            taskParamNames[name] = pnames;
            tasks[name] = ct;
        }

        // 2) methods: they are grouped by the task of their :task
        struct PendingMethod {
            string mname;
            Method * method;
        };
        vector<const Node *> meths = findSections(body, ":method");
        for (size_t i = 0; i < meths.size(); i++) {
            const Node & sec = *meths[i];
            string mname = sec.kids.size() > 1 ? sec.kids[1].atom : "";
            map<string, Node> f = fieldsOf(sec, 2);
            warnUnknownFields(sec, 2, methodFields(), "metodo " + mname, true);
            // :ordered-subtasks and :subtasks/:ordering are alternatives in
            // HDDL; preferring the ordered one silently would plan a network
            // the file does not describe
            map<string, Node>::const_iterator ord = f.find(":ordered-subtasks");
            if (ord == f.end())
                ord = f.find(":ordered-tasks");
            if (ord != f.end()) {
                const char * other = 0;
                if (f.count(":subtasks"))
                    other = ":subtasks";
                else if (f.count(":ordering"))
                    other = ":ordering";
                else if (f.count(":tasks"))
                    other = ":tasks";
                if (other)
                    diag->error("metodo " + mname + ": " + ord->first + " y " + other +
                                " a la vez");
            }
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
            // the task parameters are already in the method (renamed)
            KeyList base = *m->getParameters();

            Scope sc;
            // constants in the :task head: (= ?atParam c) goes to the precondition
            vector<pair<size_t, string> > headConsts;
            // :task arguments -> task parameters
            set<int> headConstPos;
            for (size_t pos = 0; pos + 1 < taskHead.kids.size() && pos < base.size(); pos++) {
                const Node & arg = taskHead.kids[pos + 1];
                if (arg.list)
                    continue;
                if (isVariableName(arg.atom))
                    sc.vars[arg.atom] = base[pos];
                else {
                    headConsts.push_back(make_pair(pos, arg.atom));
                    headConstPos.insert((int) pos);
                }
            }
            // the method's own parameters (those the task does not provide)
            vector<pkey> locals;
            // type guards for task parameters whose method sort is narrower
            vector<Goal *> narrowGuards;
            // the task ones are already bound: they do not need a guard
            set<int> taskParams;
            for (size_t i = 0; i < base.size(); i++)
                taskParams.insert(base[i].first);
            map<string, Node>::const_iterator pit = f.find(":parameters");
            if (pit != f.end()) {
                vector<TypedItem> ps = typedPairs(pit->second.kids, 0);
                vector<string> noDecl;
                map<string, vector<string> >::const_iterator dnit = taskParamNames.find(tname);
                const vector<string> & decl = dnit == taskParamNames.end() ? noDecl : dnit->second;
                for (size_t k = 0; k < ps.size(); k++) {
                    pkey bound;
                    bool isBound = false;
                    map<string, pkey>::const_iterator bv = sc.vars.find(ps[k].name);
                    if (bv != sc.vars.end()) {
                        bound = bv->second;
                        isBound = true;
                    }
                    else {
                        // a method parameter naming a task parameter whose :task
                        // argument is a constant is that task parameter, not a
                        // local variable
                        for (size_t pos = 0; pos < decl.size() && pos < base.size(); pos++) {
                            if (!headConstPos.count((int) pos))
                                continue;
                            if (decl[pos] != ps[k].name)
                                continue;
                            bound = base[pos];
                            sc.vars[ps[k].name] = bound;
                            isBound = true;
                            break;
                        }
                    }
                    if (isBound) {
                        // the method may declare a narrower sort for the task
                        // parameter: (type_member_<sort> ?atParam) in the precondition
                        // and the variable itself specialized to the narrower sort,
                        // so the subtasks see the method's sort (as the HPDL
                        // grammar does when it reads a typed variable)
                        if (!ps[k].type.empty() && sexp::lower(ps[k].type) != "object") {
                            string taskType = "object";
                            if (tt->isVariable(bound)) {
                                vctype * types = tt->getVariable(bound)->getTypes();
                                if (types && !types->empty())
                                    taskType = (*types)[0]->getName();
                            }
                            if (sexp::lower(taskType) != sexp::lower(ps[k].type)) {
                                narrowGuards.push_back(typeMemberGoal(bound, ps[k].type));
                                Type * nar = dom->getModificableType(ps[k].type.c_str());
                                if (nar && tt->isVariable(bound))
                                    tt->getVariable(bound)->specializeTypes(nar);
                            }
                        }
                        continue;
                    }
                    pkey v = makeVar(ps[k].name);
                    sc.vars[ps[k].name] = v;
                    locals.push_back(v);
                    // They are NOT added as method parameters: in HPDL the
                    // method parameters are those of its task and the engine
                    // matches both lists position by position. The method's own
                    // variables live only in its network/precondition.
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
            // the network :constraints are one more conjunct of the precondition,
            // right after the method's own precondition (as pandaPIparser writes)
            map<string, Node>::const_iterator cit = f.find(":constraints");
            if (cit != f.end())
                pre = conjoin(pre, constraintGoal(cit->second, &sc, "metodo " + mname));
            // a constant in the :task head constrains the task parameter
            for (size_t k = 0; k < headConsts.size(); k++)
                pre = conjoin(pre, equalityGoal(base[headConsts[k].first], headConsts[k].second));
            TaskNetwork * tn = network(f, &sc);
            addTypeGuards(&pre, tn, locals, taskParams, narrowGuards);
            m->setPrecondition(pre);
            m->setTaskNetwork(tn);
            ct->addMethod(m);
        }

        for (map<string, CompoundTask *>::iterator it = tasks.begin(); it != tasks.end(); ++it)
            dom->addTask(it->second);
    }
};

// ---------------------------------------------------------------------------
// Goals (outside the class so it can recurse with several types)
// ---------------------------------------------------------------------------

Goal * Builder::goal(const Node & original, Scope * sc) {
    Node n = rewriteEquality(original);
    if (!n.list)
        return 0;
    string h = head(n);

    if (h == "same") {
        // equality between objects: `same` is declared and used as a literal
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
        quantifiedVariables(n.kids[1], sc, fg);
        fg->setGoal(goal(n.kids[2], sc));
        return fg;
    }
    if (h == "exists" && n.kids.size() == 3) {
        ExistsGoal * eg = new ExistsGoal(engine);
        quantifiedVariables(n.kids[1], sc, eg);
        eg->setGoal(goal(n.kids[2], sc));
        return eg;
    }
    if (h == "!" && n.kids.size() == 2) {
        CutGoal * cg = new CutGoal(engine);
        cg->setGoal(goal(n.kids[1], sc));
        return cg;
    }
    if (h == "=" || h == "!=" || h == "<>" || h == "<" || h == "<=" || h == ">" || h == ">=") {
        // `=` is object equality unless one side is a number or a numeric
        // expression: `(= (fuel) 10)` is a comparison, `(= ?a ?b)` is `same`
        if (h == "=" && n.kids.size() == 3 && !numericOperand(n.kids[1]) &&
            !numericOperand(n.kids[2])) {
            ensureSamePredicate();
            Node same = n;
            same.kids[0] = sexp::atom("same");
            return literalGoal(same, sc, true);
        }
        return comparation(n, sc);
    }
    if (h == "same")
        return literalGoal(n, sc, true);

    return literalGoal(n, sc, true);
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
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
    // a (:goal ...) in the problem indicates classic PDDL/HDDL: HPDL uses
    // (:tasks-goal ...) and rejects the plain goal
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

    for (size_t k = 0; k < body.size(); k++) {
        if (body[k].kids.empty() || body[k].kids[0].list)
            continue;
        const string & sec = body[k].kids[0].atom;
        if (!domainSections().count(sec))
            diag->warning("seccion del dominio no soportada, se omite: " +
                          sexp::dump(body[k]));
    }

    Engine * engine = domain->getEngine();
    Builder b(engine, domain, 0, diag, (int) engine->getAPI()->files.size());

    vector<string> typeOrder;
    map<string, string> typeParents;
    b.buildTypes(findSection(body, ":types"), &typeOrder, &typeParents);
    b.buildConstants(findSection(body, ":constants"));
    b.buildPredicates(findSection(body, ":predicates"), &typeOrder, typeParents);
    // `:functions` may come before or after `:predicates`: it is built here,
    // before the actions, methods and problem :init/:goal need the functions
    b.buildFunctions(findSections(body, ":functions"));
    b.buildDerived(findSections(body, ":derived"));
    // The requirements are not validated, but :conditional-effects is read to
    // warn (once per domain) when a :when/:forall effect uses it undeclared.
    // :durative-actions and :timed-initial-literals are passed to the engine:
    // it only knows a domain is temporal through Domain::isTimed(), which
    // Domain::addRequirement sets for :durative-actions (:timed-initial-literals
    // implies it, see Domain::hasRequirement).
    const Node * reqSec = findSection(body, ":requirements");
    if (reqSec) {
        for (size_t k = 1; k < reqSec->kids.size(); k++) {
            if (reqSec->kids[k].list)
                continue;
            string req = sexp::lower(reqSec->kids[k].atom);
            if (req == ":conditional-effects")
                b.conditionalEffects = true;
            else if (req == ":durative-actions" || req == ":timed-initial-literals")
                domain->addRequirement(":durative-actions");
        }
    }
    b.buildActions(body);
    b.buildTasks(body);

    // requirements: the engine only needs to know there is HTN
    domain->addRequirement("strips");
    domain->addRequirement(":htn-expansion");

    // network checking, the same as the HPDL grammar does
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

    for (size_t k = 0; k < body.size(); k++) {
        if (body[k].kids.empty() || body[k].kids[0].list)
            continue;
        const string & sec = body[k].kids[0].atom;
        if (!problemSections().count(sec))
            diag->warning("seccion del problema no soportada, se omite: " +
                          sexp::dump(body[k]));
    }

    Engine * engine = problem->getEngine();
    Domain * dom = engine->getDomain();
    Builder b(engine, dom, problem, diag, (int) engine->getAPI()->files.size());
    // recover the domain preconditions (needed to compile :goal)
    for (size_t a = 0; a < info.actionPreconditions.size(); a++) {
        vector<Node> forms;
        string perr;
        if (sexp::parse(info.actionPreconditions[a].second, &forms, &perr) && forms.size() == 1)
            b.actPre[info.actionPreconditions[a].first] = forms[0];
    }

    // --- objects -----------------------------------------------------------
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

    // --- initial state -----------------------------------------------------
    const Node * initSec = findSection(body, ":init");
    if (initSec) {
        for (size_t k = 1; k < initSec->kids.size(); k++) {
            const Node & lit = initSec->kids[k];
            if (!lit.list || lit.kids.empty())
                continue;
            Builder::Scope sc;
            Literal * initLit = 0;
            // timed initial literals first: `(at 500 (p o))` and
            // `(between t1 and t2 (p o))` are shape-checked against the
            // predicate `at` the corpus also declares
            if (!b.timedInitialLiteral(lit, &sc, &initLit))
                initLit = b.initialLiteral(lit, &sc);
            if (initLit)
                problem->addToInitialState(initLit);
        }
    }

    // --- goal --------------------------------------------------------------
    // Two ways of stating what has to be done:
    //   (:htn :tasks ...)  task network (the native HTN one)
    //   (:goal (and ...))  PDDL goal, which is compiled to a task network
    //                      with one `__goal_<predicate>` task per literal
    const Node * htn = findSection(body, ":htn");
    const Node * goalSec = findSection(body, ":goal");
    TaskNetwork * goalNet = 0;

    if (htn) {
        map<string, Node> fields = fieldsOf(*htn, 1);
        for (map<string, Node>::const_iterator fi = fields.begin(); fi != fields.end();
             ++fi)
            if (!htnFields().count(fi->first))
                diag->warning(":htn: campo desconocido, se omite: " + fi->first + " " +
                              sexp::dump(fi->second));
        Builder::Scope sc;
        // The :constraints of the :htn hold at the moment the initial network is
        // chosen: they become the precondition of a synthetic root task whose
        // only method has the initial network as its subtasks. The same
        // synthetic root is used when the :htn declares :parameters without
        // :constraints: the parameters must be declared as the method locals
        // (with their type guards) or the network would leave them unbound.
        map<string, Node>::const_iterator cit = fields.find(":constraints");
        map<string, Node>::const_iterator paramit = fields.find(":parameters");
        bool hasParams = paramit != fields.end() && !paramit->second.kids.empty();
        bool hasConstraints = false;
        if (cit != fields.end()) {
            const Node & c = cit->second;
            hasConstraints = !c.kids.empty() &&
                !(sexp::lower(head(c)) == "and" && c.kids.size() == 1);
        }
        TaskNetwork * wrapped = (hasParams || hasConstraints)
            ? b.constrainedRoot(hasConstraints ? &cit->second : 0, fields, &sc, ":htn") : 0;
        if (wrapped) {
            goalNet = wrapped;
            // the wrapped network lives inside a method: its task headers
            // need their candidates resolved, as loadDomain does
            bool ch = true;
            while (ch) {
                ch = false;
                tasktablecit ti, te = dom->getEndTask();
                for (ti = dom->getBeginTask(); ti != te; ti++) {
                    if (!(*ti).second->isCompoundTask())
                        continue;
                    CompoundTask * c = (CompoundTask *) (*ti).second;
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
            goalNet = b.network(fields, &sc);
        }
        if (goalSec) {
            const Node & g = goalSec->kids.size() > 1 ? goalSec->kids[1] : sexp::list();
            b.addGoalInline(goalNet, g);
        }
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
        // the __goal_* tasks have just been created: their candidates must be
        // resolved (equivalent to the preprocessing loadDomain does)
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

    // --- type guard facts ------------------------------------------------
    // They are generated after building the goal because compiling a :goal may
    // introduce new guards (domain without methods, only actions).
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
            if (cur.empty() || sexp::lower(cur) == "object")
                continue;
            bool member = sexp::lower(cur) == sexp::lower(tp);
            if (!member) {
                // the domain type hierarchy carries every supertype edge
                Type * ot = dom->getModificableType(cur.c_str());
                Type * gt = dom->getModificableType(tp.c_str());
                member = ot && gt && ot->isSubTypeOf(gt);
            }
            if (!member)
                continue;
            LiteralEffect * g = new LiteralEffect(b.engine, id, b.newMeta("type_member_" + sanitize(tp)));
            g->addParameter(b.constant(terms[k].name));
            problem->addToInitialState(g);
        }
    }

    // --- equality between objects ----------------------------------------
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
