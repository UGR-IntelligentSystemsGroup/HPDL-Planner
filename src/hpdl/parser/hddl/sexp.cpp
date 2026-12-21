#include "hpdl/parser/hddl/sexp.hh"

#include <cctype>

namespace sexp {

Node atom(const std::string & s) {
    Node n;
    n.list = false;
    n.atom = s;
    return n;
}

Node list(void) {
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

bool parse(const std::string & text, std::vector<Node> * forms, std::string * error) {
    std::vector<std::string> toks;
    size_t i = 0, n = text.size();
    while (i < n) {
        char c = text[i];
        if (c == ';') { // comentario hasta fin de linea
            while (i < n && text[i] != '\n')
                i++;
        }
        else if (c == '(' || c == ')') {
            toks.push_back(std::string(1, c));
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
            toks.push_back(text.substr(i, j - i));
            i = j;
        }
    }

    std::vector<Node> stack;
    forms->clear();
    for (size_t t = 0; t < toks.size(); t++) {
        const std::string & tok = toks[t];
        if (tok == "(") {
            stack.push_back(list());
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
                forms->push_back(closed);
            else
                stack.back().kids.push_back(closed);
        }
        else {
            if (stack.empty())
                continue; // atomo suelto en la raiz
            stack.back().kids.push_back(atom(tok));
        }
    }
    if (!stack.empty()) {
        if (error)
            *error = "parentesis sin cerrar al final del fichero";
        return false;
    }
    return true;
}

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

} // namespace sexp
