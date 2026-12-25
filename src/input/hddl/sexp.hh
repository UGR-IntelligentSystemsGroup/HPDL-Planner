/**
 * @file sexp.hh
 * @brief Reader of S-expressions (Lisp lists) used by the frontends that,
 *        like HDDL, describe the problem in parenthesized form.
 *
 * It is domain independent: here only the tree is built and printed.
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

/// First element of the node if it is a list of atoms ("" otherwise).
const std::string & head(const Node & n);

/// Converts the text into a list of top-level expressions.
bool parse(const std::string & text, std::vector<Node> * forms, std::string * error);

/// Serializes the node.
std::string dump(const Node & n);

/// Lowercase version of an ASCII string.
std::string lower(const std::string & s);

} // namespace sexp

#endif
