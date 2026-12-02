/**
 * @file sexp.hh
 * @brief Lector de expresiones S (listas Lisp) usado por los frontends que,
 *        como HDDL, describen el problema en formato parentizado.
 *
 * Es independiente del dominio: aqui solo se construye el arbol y se imprime.
 */

#ifndef HPDL_PARSER_SEXP_HH
#define HPDL_PARSER_SEXP_HH

#include <string>
#include <vector>

namespace sexp {

struct Node {
    bool list;
    std::string atom;
    std::vector<Node> kids;

    Node(void) : list(false) {}
};

Node atom(const std::string & s);
Node list(void);

/// Primer elemento del nodo si es una lista de atomos ("" en otro caso).
const std::string & head(const Node & n);

/// Convierte el texto en una lista de expresiones de primer nivel.
bool parse(const std::string & text, std::vector<Node> * forms, std::string * error);

/// Serializa el nodo.
std::string dump(const Node & n);

/// Version en minusculas de una cadena ASCII.
std::string lower(const std::string & s);

} // namespace sexp

#endif
