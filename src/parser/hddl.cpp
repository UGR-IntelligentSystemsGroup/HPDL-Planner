/**
 * @file hddl.cpp
 * @brief Traduccion HDDL -> HPDL para que SIADEX lea dominios de la competicion
 *        IPC directamente (ver hddl.hh para la correspondencia completa).
 */

#include "hpdl/parser/hddl.hh"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace hddl {

namespace {

// --------------------------------------------------------------------------
// Arbol de expresiones S
// --------------------------------------------------------------------------

struct Node {
    bool list;
    std::string atom;
    std::vector<Node> kids;

    Node(void) : list(false) {}
};

Node makeAtom(const std::string & s) {
    Node n;
    n.list = false;
    n.atom = s;
    return n;
}

Node makeList(void) {
    Node n;
    n.list = true;
    return n;
}

const std::string & head(const Node & n) {
    static const std::string empty;
    if (!n.list || n.kids.empty() || n.kids[0].list)
        return empty;
    return n.kids[0].atom;
}

std::string lower(const std::string & s) {
    std::string r(s);
    for (size_t i = 0; i < r.size(); i++)
        r[i] = (char) std::tolower((unsigned char) r[i]);
    return r;
}

/// Trocea el texto en parentesis y atomos, descartando comentarios `;`.
bool tokenize(const std::string & text, std::vector<std::string> * toks) {
    size_t i = 0, n = text.size();
    while (i < n) {
        char c = text[i];
        if (c == ';') {
            while (i < n && text[i] != '\n')
                i++;
        }
        else if (c == '(' || c == ')') {
            toks->push_back(std::string(1, c));
            i++;
        }
        else if (std::isspace((unsigned char) c)) {
            i++;
        }
        else {
            size_t j = i;
            while (j < n && !std::isspace((unsigned char) text[j]) && text[j] != '(' &&
                   text[j] != ')' && text[j] != ';')
                j++;
            toks->push_back(text.substr(i, j - i));
            i = j;
        }
    }
    return true;
}

bool parseForms(const std::string & text, std::vector<Node> * forms, std::string * error) {
    std::vector<std::string> toks;
    tokenize(text, &toks);
    size_t pos = 0;

    // recorrido recursivo con pila explicita (evita recursion profunda)
    std::vector<Node> stack;
    std::vector<Node> out;
    for (size_t t = 0; t < toks.size(); t++) {
        const std::string & tok = toks[t];
        if (tok == "(") {
            stack.push_back(makeList());
        }
        else if (tok == ")") {
            if (stack.empty()) {
                if (error)
                    *error = "parentesis de cierre sin abrir";
                return false;
            }
            Node closed = stack.back();
            stack.pop_back();
            if (stack.empty())
                out.push_back(closed);
            else
                stack.back().kids.push_back(closed);
        }
        else {
            if (stack.empty())
                continue; // atomo suelto en la raiz: se ignora
            stack.back().kids.push_back(makeAtom(tok));
        }
        pos = t;
    }
    (void) pos;
    if (!stack.empty()) {
        if (error)
            *error = "parentesis sin cerrar al final del fichero";
        return false;
    }
    *forms = out;
    return true;
}

// --------------------------------------------------------------------------
// Impresion
// --------------------------------------------------------------------------

std::string dump(const Node & n) {
    if (!n.list)
        return n.atom;
    std::string r = "(";
    for (size_t i = 0; i < n.kids.size(); i++) {
        if (i)
            r += " ";
        r += dump(n.kids[i]);
    }
    r += ")";
    return r;
}

/// Copia de `n` renombrando variables segun `map`.
Node renameNode(const Node & n, const std::map<std::string, std::string> & map) {
    if (!n.list) {
        std::map<std::string, std::string>::const_iterator it = map.find(n.atom);
        return makeAtom(it == map.end() ? n.atom : it->second);
    }
    Node r = makeList();
    for (size_t i = 0; i < n.kids.size(); i++)
        r.kids.push_back(renameNode(n.kids[i], map));
    return r;
}

/// Recorre el arbol recogiendo los nombres de variable que aparecen.
void collectVars(const Node & n, std::vector<std::string> * vars) {
    if (!n.list) {
        if (!n.atom.empty() && n.atom[0] == '?')
            vars->push_back(n.atom);
        return;
    }
    for (size_t i = 0; i < n.kids.size(); i++)
        collectVars(n.kids[i], vars);
}

// --------------------------------------------------------------------------
// Listas tipadas PDDL:  (?x ?y - tipo ?z - otro)
// --------------------------------------------------------------------------

struct TypedItem {
    std::string name;
    std::string type; // vacio si no se declaro
    TypedItem(const std::string & n, const std::string & t) : name(n), type(t) {}
};

std::vector<TypedItem> typedPairs(const std::vector<Node> & items, size_t from) {
    std::vector<TypedItem> out;
    std::vector<std::string> pending;
    for (size_t i = from; i < items.size(); i++) {
        const Node & e = items[i];
        if (!e.list && e.atom == "-") {
            if (i + 1 < items.size()) {
                const Node & t = items[i + 1];
                std::string tn = t.list ? (t.kids.size() > 1 ? dump(t.kids[1]) : "object")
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

std::map<std::string, std::string> varTypes(const std::vector<Node> & items, size_t from) {
    std::map<std::string, std::string> m;
    std::vector<TypedItem> tp = typedPairs(items, from);
    for (size_t i = 0; i < tp.size(); i++)
        if (!tp[i].name.empty() && tp[i].name[0] == '?')
            m[tp[i].name] = tp[i].type;
    return m;
}

// --------------------------------------------------------------------------
// Tipos
// --------------------------------------------------------------------------

std::string sanitize(const std::string & t) {
    std::string r(t);
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] == '-')
            r[i] = '_';
    return r;
}

/// Cadena de supertipos de `t` (de la mas especifica a la mas general).
std::vector<std::string> ancestors(const std::string & t,
                                   const std::map<std::string, std::string> & parents) {
    std::vector<std::string> out;
    std::string cur = t;
    for (int guard = 0; guard < 64; guard++) {
        std::map<std::string, std::string>::const_iterator it = parents.find(cur);
        if (it == parents.end())
            break;
        bool repeated = false;
        for (size_t i = 0; i < out.size() && !repeated; i++)
            repeated = lower(out[i]) == lower(cur);
        if (repeated)
            break;
        out.push_back(cur);
        cur = it->second;
    }
    bool repeated = false;
    for (size_t i = 0; i < out.size() && !repeated; i++)
        repeated = lower(out[i]) == lower(cur);
    if (!repeated && lower(cur) != "object")
        out.push_back(cur);
    return out;
}

// --------------------------------------------------------------------------
// Redes de tareas
// --------------------------------------------------------------------------

struct Subtask {
    std::string id; // etiqueta del :ordering ("" si no la tiene)
    Node atom;      // (nombre ?x ?y)
    Subtask(void) : atom(makeAtom("")) {}
};

/// Cuerpo de `:subtasks` / `:ordered-subtasks` (se le puede pasar la seccion
/// completa o solo su lista de elementos).
std::vector<Subtask> subtasks(const Node & section) {
    std::vector<Node> body;
    for (size_t i = 0; i < section.kids.size(); i++) {
        const Node & k = section.kids[i];
        if (!k.list && !k.atom.empty() && k.atom[0] == ':')
            continue; // la propia palabra clave
        body.push_back(k);
    }
    if (body.size() == 1 && body[0].list && head(body[0]) == "and")
        body.assign(body[0].kids.begin() + 1, body[0].kids.end());
    else if (!body.empty() && !body[0].list && body[0].atom == "and")
        body.erase(body.begin());
    if (!body.empty() && !body[0].list) {
        Subtask s;
        s.atom = makeList();
        s.atom.kids = body;
        std::vector<Subtask> r;
        r.push_back(s);
        return r;
    }

    std::vector<Subtask> out;
    for (size_t i = 0; i < body.size(); i++) {
        const Node & item = body[i];
        if (!item.list || item.kids.empty())
            continue;
        Subtask s;
        // (id (tarea ...)) frente a (tarea ...)
        if (item.kids.size() >= 2 && item.kids[1].list && !item.kids[0].list) {
            s.id = item.kids[0].atom;
            s.atom = item.kids[1];
        }
        else {
            s.atom = item;
        }
        out.push_back(s);
    }
    return out;
}

/// Pares (antes, despues) de `:ordering`.
std::vector<std::pair<std::string, std::string> > ordering(const Node * section) {
    std::vector<std::pair<std::string, std::string> > out;
    if (!section || !section->list)
        return out;
    std::vector<Node> body;
    for (size_t i = 0; i < section->kids.size(); i++) {
        const Node & k = section->kids[i];
        if (!k.list && !k.atom.empty() && k.atom[0] == ':')
            continue;
        body.push_back(k);
    }
    if (body.size() == 1 && body[0].list && head(body[0]) == "and")
        body.assign(body[0].kids.begin() + 1, body[0].kids.end());
    else if (!body.empty() && !body[0].list && body[0].atom == "and")
        body.erase(body.begin());
    for (size_t i = 0; i < body.size(); i++) {
        const Node & it = body[i];
        if (!it.list)
            continue;
        if (head(it) == "<" && it.kids.size() >= 3)
            out.push_back(std::make_pair(dump(it.kids[1]), dump(it.kids[2])));
        else if (it.kids.size() == 3 && !it.kids[1].list && it.kids[1].atom == "<")
            out.push_back(std::make_pair(dump(it.kids[0]), dump(it.kids[2])));
    }
    return out;
}

/// Agrupa las subtareas por nivel de camino maximo respetando el orden parcial.
bool layering(const std::vector<Subtask> & entries,
              const std::vector<std::pair<std::string, std::string> > & pairs,
              std::vector<std::vector<size_t> > * levels, std::string * error) {
    int n = (int) entries.size();
    std::vector<int> level(n, 0);
    std::vector<std::vector<int> > succ(n);

    for (size_t p = 0; p < pairs.size(); p++) {
        for (int i = 0; i < n; i++) {
            if (entries[i].id.empty() || entries[i].id != pairs[p].first)
                continue;
            for (int j = 0; j < n; j++) {
                if (!entries[j].id.empty() && entries[j].id == pairs[p].second)
                    succ[i].push_back(j);
            }
        }
    }

    // deteccion de ciclos (relajacion de Bellman-Ford acotada)
    std::vector<int> dist(n, 0);
    for (int it = 0; it < n; it++) {
        bool changed = false;
        for (int i = 0; i < n; i++)
            for (size_t k = 0; k < succ[i].size(); k++) {
                int j = succ[i][k];
                if (dist[j] < dist[i] + 1) {
                    dist[j] = dist[i] + 1;
                    changed = true;
                }
            }
        if (!changed)
            break;
        if (it == n - 1) {
            if (error)
                *error = "el :ordering del metodo tiene un ciclo";
            return false;
        }
    }

    int maxl = 0;
    for (int i = 0; i < n; i++)
        maxl = std::max(maxl, dist[i]);
    levels->assign(maxl + 1, std::vector<size_t>());
    for (int i = 0; i < n; i++)
        (*levels)[dist[i]].push_back((size_t) i);
    return true;
}

/// Emite la red: `( a b )` secuencial, `[ a b ]` en paralelo y una lista de
/// niveles cuando hay orden parcial.
std::string emitNetwork(const std::vector<Subtask> & entries, bool ordered,
                        const std::vector<std::pair<std::string, std::string> > & pairs,
                        std::string * error) {
    (void) error;
    if (entries.empty())
        return "()";
    if (entries.size() == 1)
        return dump(entries[0].atom);

    std::vector<std::string> atoms;
    for (size_t i = 0; i < entries.size(); i++)
        atoms.push_back(dump(entries[i].atom));

    if (ordered) {
        std::string r = "( ";
        for (size_t i = 0; i < atoms.size(); i++) {
            if (i)
                r += " ";
            r += atoms[i];
        }
        return r + " )";
    }

    std::vector<std::vector<size_t> > levels;
    std::string lerr;
    if (pairs.empty()) {
        levels.push_back(std::vector<size_t>());
        for (size_t i = 0; i < entries.size(); i++)
            levels.back().push_back(i);
    }
    else if (!layering(entries, pairs, &levels, &lerr)) {
        // ante un orden ciclico se degrada a paralelo (el caso es degenerado)
        levels.clear();
        levels.push_back(std::vector<size_t>());
        for (size_t i = 0; i < entries.size(); i++)
            levels.back().push_back(i);
    }

    if (levels.size() == 1) {
        std::string r = "[ ";
        for (size_t i = 0; i < levels[0].size(); i++) {
            if (i)
                r += " ";
            r += atoms[levels[0][i]];
        }
        return r + " ]";
    }

    std::string r = "( ";
    for (size_t l = 0; l < levels.size(); l++) {
        if (l)
            r += " ";
        if (levels[l].size() == 1) {
            r += atoms[levels[l][0]];
        }
        else {
            r += "[ ";
            for (size_t i = 0; i < levels[l].size(); i++) {
                if (i)
                    r += " ";
                r += atoms[levels[l][i]];
            }
            r += " ]";
        }
    }
    return r + " )";
}

/// Red de un metodo o de la seccion `:htn` del problema.
std::string methodNetwork(const std::map<std::string, Node> & fields, std::string * error) {
    std::map<std::string, Node>::const_iterator it;
    it = fields.find(":ordered-subtasks");
    if (it == fields.end())
        it = fields.find(":ordered-tasks");
    if (it != fields.end())
        return emitNetwork(subtasks(it->second), true,
                           std::vector<std::pair<std::string, std::string> >(), error);

    it = fields.find(":subtasks");
    if (it == fields.end())
        it = fields.find(":tasks");
    if (it == fields.end())
        return "()";
    std::map<std::string, Node>::const_iterator ord = fields.find(":ordering");
    return emitNetwork(subtasks(it->second), false,
                       ordering(ord == fields.end() ? 0 : &ord->second), error);
}

// --------------------------------------------------------------------------
// Utilidades de secciones
// --------------------------------------------------------------------------

const Node * section(const std::vector<Node> & body, const std::string & kw) {
    for (size_t i = 0; i < body.size(); i++)
        if (body[i].list && head(body[i]) == kw)
            return &body[i];
    return 0;
}

std::vector<const Node *> sections(const std::vector<Node> & body, const std::string & kw) {
    std::vector<const Node *> r;
    for (size_t i = 0; i < body.size(); i++)
        if (body[i].list && head(body[i]) == kw)
            r.push_back(&body[i]);
    return r;
}

/// Convierte `(= ?a ?b)` (igualdad entre objetos) en `(same ?a ?b)`.
Node rewriteEquality(const Node & n, bool * used) {
    if (!n.list)
        return n;
    Node r = makeList();
    for (size_t i = 0; i < n.kids.size(); i++)
        r.kids.push_back(rewriteEquality(n.kids[i], used));
    if (head(r) == "=" && r.kids.size() == 3) {
        const Node & a = r.kids[1];
        const Node & b = r.kids[2];
        bool numeric = false;
        const Node * pair[2] = { &a, &b };
        for (int k = 0; k < 2; k++) {
            if (!pair[k]->list) {
                const std::string & s = pair[k]->atom;
                size_t i = 0;
                if (i < s.size() && (s[i] == '+' || s[i] == '-'))
                    i++;
                bool digits = i < s.size();
                bool dot = false;
                for (; i < s.size(); i++) {
                    if (s[i] == '.' && !dot)
                        dot = true;
                    else if (!std::isdigit((unsigned char) s[i]))
                        digits = false;
                }
                if (digits)
                    numeric = true;
            }
            else {
                numeric = true; // expresion aritmetica
            }
        }
        if (!numeric) {
            Node same = makeList();
            same.kids.push_back(makeAtom("same"));
            same.kids.push_back(a);
            same.kids.push_back(b);
            if (used)
                *used = true;
            return same;
        }
    }
    return r;
}

} // namespace

// --------------------------------------------------------------------------
// Deteccion
// --------------------------------------------------------------------------

bool looksLikeHddl(const std::string & text) {
    std::vector<Node> forms;
    std::string err;
    if (!parseForms(text, &forms, &err)) {
        // sin arbol fiable, heuristica textual sobre marcas exclusivas de HDDL
        std::string low = lower(text);
        return low.find(":hierarchy") != std::string::npos ||
               low.find(":ordered-subtasks") != std::string::npos ||
               low.find(":ordered-tasks") != std::string::npos ||
               low.find("method-preconditions") != std::string::npos;
    }

    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define)
        return false;

    std::vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    // marcas de HDDL en los requisitos
    const Node * reqSec = section(body, ":requirements");
    if (reqSec) {
        for (size_t k = 1; k < reqSec->kids.size(); k++) {
            if (reqSec->kids[k].list)
                continue;
            std::string r = lower(reqSec->kids[k].atom);
            if (r == ":hierarchy" || r == ":ordered-subtasks" || r == ":ordered-tasks" ||
                r == ":method-preconditions" || r == ":task-preconditions")
                return true;
        }
    }

    // `(:htn ...)` en el problema
    if (section(body, ":htn"))
        return true;

    // metodos en la raiz del dominio (en HPDL van dentro de su (:task ...))
    if (section(body, ":method"))
        return true;

    // tareas declaradas sin metodos anidados ni red de tareas
    std::vector<const Node *> taskSecs = sections(body, ":task");
    for (size_t i = 0; i < taskSecs.size(); i++) {
        bool htnBody = false;
        for (size_t k = 2; k < taskSecs[i]->kids.size() && !htnBody; k++)
            if (taskSecs[i]->kids[k].list && head(taskSecs[i]->kids[k]) == ":method")
                htnBody = true;
        if (!htnBody)
            return true;
    }
    return false;
}

bool readWholeFile(const char * fileName, std::string * content) {
    std::ifstream f(fileName, std::ios::in | std::ios::binary);
    if (!f.is_open())
        return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    *content = ss.str();
    return true;
}

// --------------------------------------------------------------------------
// Dominio
// --------------------------------------------------------------------------

bool convertDomain(const std::string & text, std::string * outDomain, DomainMeta * meta,
                   std::vector<std::string> * warnings, std::string * error) {
    std::vector<Node> forms;
    if (!parseForms(text, &forms, error))
        return false;

    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define || define->kids.size() < 2 || !define->kids[1].list) {
        if (error)
            *error = "no se encontro (define (domain ...)) en el dominio";
        return false;
    }
    std::string name = "domain";
    if (define->kids[1].kids.size() > 1)
        name = define->kids[1].kids[1].atom;

    std::vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    DomainMeta dm;

    // --- tipos -------------------------------------------------------------
    const Node * typesSec = section(body, ":types");
    std::vector<TypedItem> tpairs;
    if (typesSec)
        tpairs = typedPairs(typesSec->kids, 1);
    for (size_t i = 0; i < tpairs.size(); i++) {
        if (lower(tpairs[i].name) == "object")
            continue;
        dm.types.push_back(tpairs[i].name);
        dm.parents[tpairs[i].name] = tpairs[i].type.empty() ? "object" : tpairs[i].type;
    }
    // supertipos citados pero no declarados: se anaden como hijos de object
    std::vector<std::string> extra;
    for (size_t i = 0; i < dm.types.size(); i++) {
        std::string p = dm.parents[dm.types[i]];
        if (lower(p) == "object")
            continue;
        if (std::find(dm.types.begin(), dm.types.end(), p) != dm.types.end())
            continue;
        if (std::find(extra.begin(), extra.end(), p) != extra.end())
            continue;
        extra.push_back(p);
        dm.parents[p] = "object";
    }
    for (size_t i = 0; i < extra.size(); i++)
        dm.types.push_back(extra[i]);

    // --- constantes --------------------------------------------------------
    const Node * constSec = section(body, ":constants");
    if (constSec) {
        std::vector<TypedItem> cs = typedPairs(constSec->kids, 1);
        for (size_t i = 0; i < cs.size(); i++)
            dm.constants.push_back(std::make_pair(cs[i].name, cs[i].type));
    }

    // --- igualdad ----------------------------------------------------------
    bool usesSame = false;
    // se activa si algun metodo no tiene subtareas (ver mas abajo)
    bool needsNoop = false;

    // --- tareas y metodos --------------------------------------------------
    struct TaskDef {
        std::string name;
        std::vector<std::string> params;
        std::vector<std::string> methods;
    };
    std::vector<TaskDef> tasks;
    std::map<std::string, size_t> taskIndex;

    std::vector<const Node *> taskSecs = sections(body, ":task");
    for (size_t i = 0; i < taskSecs.size(); i++) {
        const Node & sec = *taskSecs[i];
        TaskDef td;
        td.name = sec.kids.size() > 1 ? sec.kids[1].atom : "";
        Node psec = makeList();
        for (size_t k = 2; k + 1 < sec.kids.size(); k++) {
            if (!sec.kids[k].list && sec.kids[k].atom == ":parameters") {
                psec = sec.kids[k + 1];
                break;
            }
        }
        std::vector<TypedItem> ps = typedPairs(psec.kids, 0);
        for (size_t k = 0; k < ps.size(); k++)
            td.params.push_back(ps[k].name);
        taskIndex[td.name] = tasks.size();
        tasks.push_back(td);
    }

    // nombre de metodo -> texto HPDL, agrupado por tarea
    std::vector<std::pair<std::string, std::string> > methodOut;
    std::vector<const Node *> methodSecs = sections(body, ":method");
    for (size_t i = 0; i < methodSecs.size(); i++) {
        const Node & sec = *methodSecs[i];
        std::string mname = sec.kids.size() > 1 ? sec.kids[1].atom : "";

        std::map<std::string, Node> fields;
        for (size_t k = 2; k + 1 < sec.kids.size(); k++) {
            if (!sec.kids[k].list && !sec.kids[k].atom.empty() && sec.kids[k].atom[0] == ':')
                fields[sec.kids[k].atom] = sec.kids[k + 1];
        }

        std::map<std::string, std::string> pmap;
        std::map<std::string, Node>::const_iterator pit = fields.find(":parameters");
        if (pit != fields.end())
            pmap = varTypes(pit->second.kids, 0);

        std::map<std::string, Node>::const_iterator tit = fields.find(":task");
        if (tit == fields.end()) {
            if (warnings)
                warnings->push_back("metodo " + mname + " sin :task, se omite");
            continue;
        }
        const Node & taskHead = tit->second;
        if (taskHead.kids.empty())
            continue;
        std::string tname = taskHead.kids[0].atom;

        // variables usadas en el metodo
        std::vector<std::string> usedv;
        const char * keys[] = { ":precondition", ":subtasks", ":ordered-subtasks",
                                ":tasks", ":ordered-tasks", 0 };
        for (int k = 0; keys[k]; k++) {
            std::map<std::string, Node>::const_iterator f = fields.find(keys[k]);
            if (f != fields.end())
                collectVars(f->second, &usedv);
        }
        std::map<std::string, std::string>::const_iterator pm;
        for (pm = pmap.begin(); pm != pmap.end(); pm++)
            usedv.push_back(pm->first);

        // renombrado: los argumentos del :task toman los nombres de los
        // parametros declarados por la tarea, para que el metodo enlace con
        // ella; el resto de variables se conserva.
        std::map<std::string, std::string> rename;
        std::vector<std::string> declParams;
        std::map<std::string, size_t>::const_iterator ti = taskIndex.find(tname);
        if (ti != taskIndex.end())
            declParams = tasks[ti->second].params;
        for (size_t pos = 0; pos + 1 < taskHead.kids.size(); pos++) {
            const Node & arg = taskHead.kids[pos + 1];
            if (!arg.list && !arg.atom.empty() && arg.atom[0] == '?' && pos < declParams.size())
                rename[arg.atom] = declParams[pos];
        }
        std::vector<std::string> taken;
        for (size_t k = 0; k < declParams.size(); k++)
            taken.push_back(declParams[k]);
        std::map<std::string, std::string>::const_iterator rn;
        for (rn = rename.begin(); rn != rename.end(); rn++)
            taken.push_back(rn->second);

        std::sort(usedv.begin(), usedv.end());
        usedv.erase(std::unique(usedv.begin(), usedv.end()), usedv.end());
        for (size_t k = 0; k < usedv.size(); k++) {
            const std::string & v = usedv[k];
            if (rename.find(v) != rename.end())
                continue;
            std::string nv = v;
            int suffix = 0;
            while (std::find(taken.begin(), taken.end(), nv) != taken.end()) {
                suffix++;
                std::ostringstream os;
                os << v << "_m" << suffix;
                nv = os.str();
            }
            rename[v] = nv;
            taken.push_back(nv);
        }

        // el conjunto de variables que ya aporta la cabecera de la tarea
        std::vector<std::string> bound;
        for (size_t pos = 0; pos + 1 < taskHead.kids.size(); pos++) {
            const Node & arg = taskHead.kids[pos + 1];
            if (!arg.list && !arg.atom.empty() && arg.atom[0] == '?') {
                std::map<std::string, std::string>::const_iterator r = rename.find(arg.atom);
                bound.push_back(r == rename.end() ? arg.atom : r->second);
            }
        }

        // guardas de tipo para las variables que el metodo introduce
        std::vector<std::string> guards;
        for (size_t k = 0; k < usedv.size(); k++) {
            std::string nv = rename[usedv[k]];
            if (std::find(bound.begin(), bound.end(), nv) != bound.end())
                continue;
            std::string t = pmap.count(usedv[k]) ? pmap[usedv[k]] : std::string();
            if (!t.empty() && lower(t) != "object")
                guards.push_back("(type_member_" + sanitize(t) + " " + nv + " - " + t + ")");
        }

        // precondicion
        std::string preTxt;
        std::map<std::string, Node>::const_iterator pre = fields.find(":precondition");
        std::vector<std::string> parts = guards;
        if (pre != fields.end()) {
            Node rp = rewriteEquality(renameNode(pre->second, rename), &usesSame);
            if (head(rp) == "and") {
                for (size_t k = 1; k < rp.kids.size(); k++)
                    parts.push_back(dump(rp.kids[k]));
            }
            else if (!rp.kids.empty()) {
                parts.push_back(dump(rp));
            }
        }
        if (parts.size() == 1) {
            preTxt = parts[0];
        }
        else if (!parts.empty()) {
            preTxt = "(and";
            for (size_t k = 0; k < parts.size(); k++)
                preTxt += " " + parts[k];
            preTxt += ")";
        }

        // red de subtareas (renombrando sus variables)
        std::string nerr;
        std::string net = methodNetwork(fields, &nerr);
        if (!nerr.empty() && warnings)
            warnings->push_back("metodo " + mname + ": " + nerr);
        if (net == "()") {
            // un metodo sin subtareas deja la red vacia; HPDL lo representa con
            // una tarea `()` que el motor no sabe expandir, asi que se usa una
            // accion vacia explicita (misma semantica: no hay nada que hacer)
            net = "(noop-empty)";
            needsNoop = true;
        }
        if (!rename.empty()) {
            Node parsed = makeList();
            std::vector<Node> nf;
            std::string perr;
            if (parseForms(net, &nf, &perr) && nf.size() == 1)
                parsed = renameNode(nf[0], rename);
            net = dump(parsed);
        }

        if (fields.find(":constraints") != fields.end() && warnings) {
            const Node & c = fields.find(":constraints")->second;
            if (!(c.kids.size() == 1 && head(c) == "and"))
                warnings->push_back("metodo " + mname +
                                    ": :constraints ignoradas (no expresables en HPDL)");
        }

        std::string txt = "(:method " + mname + "\n  ";
        if (!preTxt.empty())
            txt += ":precondition " + preTxt + "\n  ";
        txt += ":tasks " + net + ")";
        methodOut.push_back(std::make_pair(tname, txt));
    }

    for (size_t i = 0; i < methodOut.size(); i++) {
        if (taskIndex.find(methodOut[i].first) == taskIndex.end()) {
            if (warnings)
                warnings->push_back("metodo para tarea no declarada: " + methodOut[i].first +
                                    " (se crea una tarea vacia)");
            TaskDef td;
            td.name = methodOut[i].first;
            taskIndex[td.name] = tasks.size();
            tasks.push_back(td);
        }
        tasks[taskIndex[methodOut[i].first]].methods.push_back(methodOut[i].second);
    }

    // --- acciones (se completa :effect si falta) ---------------------------
    std::vector<Node> actions;
    const char * actionKeys[] = { ":action", ":durative-action", 0 };
    for (int k = 0; actionKeys[k]; k++) {
        std::vector<const Node *> as = sections(body, actionKeys[k]);
        for (size_t i = 0; i < as.size(); i++) {
            Node a = *as[i];
            bool hasEffect = false;
            for (size_t j = 2; j + 1 < a.kids.size(); j++) {
                if (a.kids[j].list)
                    continue;
                if (a.kids[j].atom == ":precondition")
                    a.kids[j + 1] = rewriteEquality(a.kids[j + 1], &usesSame);
                if (a.kids[j].atom == ":effect")
                    hasEffect = true;
            }
            if (!hasEffect) {
                a.kids.push_back(makeAtom(":effect"));
                a.kids.push_back(makeList());
            }
            actions.push_back(a);
        }
    }

    // --- requisitos --------------------------------------------------------
    std::vector<std::string> reqs;
    const Node * reqSec = section(body, ":requirements");
    if (reqSec) {
        for (size_t k = 1; k < reqSec->kids.size(); k++) {
            if (reqSec->kids[k].list)
                continue;
            std::string r = lower(reqSec->kids[k].atom);
            if (r == ":hierarchy" || r == ":htn" || r == ":method-preconditions" ||
                r == ":ordered-subtasks" || r == ":ordered-tasks" || r == ":task-preconditions" ||
                r == ":multi-agent")
                continue;
            if (std::find(reqs.begin(), reqs.end(), r) != reqs.end())
                continue;
            reqs.push_back(r);
        }
    }
    if (!dm.types.empty() && std::find(reqs.begin(), reqs.end(), ":typing") == reqs.end())
        reqs.insert(reqs.begin(), ":typing");
    reqs.push_back(":htn-expansion");

    // --- salida ------------------------------------------------------------
    std::ostringstream out;
    out << "(define (domain " << name << ")\n";
    out << "  (:requirements";
    for (size_t i = 0; i < reqs.size(); i++)
        out << " " << reqs[i];
    out << ")\n";

    if (!dm.types.empty()) {
        out << "  (:types";
        for (size_t i = 0; i < dm.types.size(); i++) {
            const std::string & t = dm.types[i];
            const std::string & p = dm.parents[t];
            out << " " << t << " - " << (p.empty() ? "object" : p);
        }
        out << ")\n";
    }
    if (constSec)
        out << "  " << dump(*constSec) << "\n";

    const Node * predsSec = section(body, ":predicates");
    out << "  (:predicates\n";
    if (predsSec) {
        for (size_t k = 1; k < predsSec->kids.size(); k++)
            out << "    " << dump(predsSec->kids[k]) << "\n";
    }
    for (size_t i = 0; i < dm.types.size(); i++)
        out << "    (type_member_" << sanitize(dm.types[i]) << " ?v - object)\n";
    if (usesSame)
        out << "    (same ?a - object ?b - object)\n";
    out << "  )\n";

    for (size_t i = 0; i < actions.size(); i++)
        out << "  " << dump(actions[i]) << "\n";
    if (needsNoop)
        out << "  (:action noop-empty :parameters () :precondition () :effect ())\n";

    const char * otherKeys[] = { ":functions", ":derived", 0 };
    for (int k = 0; otherKeys[k]; k++) {
        std::vector<const Node *> os = sections(body, otherKeys[k]);
        for (size_t i = 0; i < os.size(); i++)
            out << "  " << dump(*os[i]) << "\n";
    }

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].methods.empty()) {
            if (warnings)
                warnings->push_back("tarea sin metodos, se omite: " + tasks[i].name);
            continue;
        }
        out << "  (:task " << tasks[i].name << "\n    :parameters (";
        for (size_t k = 0; k < tasks[i].params.size(); k++) {
            if (k)
                out << " ";
            out << tasks[i].params[k];
        }
        out << ")\n";
        for (size_t k = 0; k < tasks[i].methods.size(); k++)
            out << "    " << tasks[i].methods[k] << "\n";
        out << "  )\n";
    }
    out << ")\n";

    dm.usesSame = usesSame;
    dm.name = name;
    *outDomain = out.str();
    *meta = dm;
    return true;
}

// --------------------------------------------------------------------------
// Problema
// --------------------------------------------------------------------------

bool convertProblem(const std::string & text, const DomainMeta & meta,
                    std::string * outProblem, std::vector<std::string> * warnings,
                    std::string * error) {
    std::vector<Node> forms;
    if (!parseForms(text, &forms, error))
        return false;

    const Node * define = 0;
    for (size_t i = 0; i < forms.size() && !define; i++)
        if (head(forms[i]) == "define")
            define = &forms[i];
    if (!define || define->kids.size() < 2 || !define->kids[1].list) {
        if (error)
            *error = "no se encontro (define (problem ...)) en el problema";
        return false;
    }
    std::string name = "problem";
    if (define->kids[1].kids.size() > 1)
        name = define->kids[1].kids[1].atom;

    std::vector<Node> body;
    for (size_t i = 2; i < define->kids.size(); i++)
        if (define->kids[i].list)
            body.push_back(define->kids[i]);

    // --- objetivos HTN -----------------------------------------------------
    std::string nerr;
    std::string net = "()";
    const Node * htnSec = section(body, ":htn");
    if (htnSec) {
        std::map<std::string, Node> fields;
        for (size_t k = 1; k + 1 < htnSec->kids.size(); k++) {
            if (!htnSec->kids[k].list && !htnSec->kids[k].atom.empty() &&
                htnSec->kids[k].atom[0] == ':')
                fields[htnSec->kids[k].atom] = htnSec->kids[k + 1];
        }
        net = methodNetwork(fields, &nerr);
        std::map<std::string, Node>::const_iterator c = fields.find(":constraints");
        if (c != fields.end() && warnings) {
            if (!(c->second.kids.size() == 1 && head(c->second) == "and"))
                warnings->push_back("problema: :constraints del :htn ignoradas");
        }
    }
    else if (warnings) {
        warnings->push_back("problema sin seccion :htn");
    }

    if (section(body, ":goal") && warnings)
        warnings->push_back("problema: el :goal PDDL se ignora (SIADEX solo planifica "
                            "redes de tareas)");

    // --- salida ------------------------------------------------------------
    std::ostringstream out;
    out << "(define (problem " << name << ")\n";
    if (!meta.name.empty())
        out << "  (:domain " << meta.name << ")\n";

    const Node * objSec = section(body, ":objects");
    std::vector<TypedItem> objects;
    if (objSec) {
        out << "  " << dump(*objSec) << "\n";
        objects = typedPairs(objSec->kids, 1);
    }

    out << "  (:init\n";
    const Node * initSec = section(body, ":init");
    if (initSec) {
        for (size_t k = 1; k < initSec->kids.size(); k++)
            out << "    " << dump(initSec->kids[k]) << "\n";
    }
    for (size_t i = 0; i < objects.size(); i++) {
        if (objects[i].type.empty())
            continue;
        std::vector<std::string> anc = ancestors(objects[i].type, meta.parents);
        for (size_t k = 0; k < anc.size(); k++)
            out << "    (type_member_" << sanitize(anc[k]) << " " << objects[i].name << ")\n";
    }
    if (meta.usesSame) {
        for (size_t i = 0; i < objects.size(); i++)
            out << "    (same " << objects[i].name << " " << objects[i].name << ")\n";
        for (size_t i = 0; i < meta.constants.size(); i++)
            out << "    (same " << meta.constants[i].first << " "
                << meta.constants[i].first << ")\n";
    }
    out << "  )\n";

    out << "  (:tasks-goal\n    :tasks " << net << ")\n";
    out << ")\n";

    *outProblem = out.str();
    return true;
}

} // namespace hddl
