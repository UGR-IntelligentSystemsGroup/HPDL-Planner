/**
 * @file hddl.hh
 * @brief HDDL frontend: reads HDDL (IPC) domains and problems and converts them into
 *        the internal structures of the planner (Domain / Problem).
 *
 * Parser layers (see README, section "Arquitectura de entrada"):
 *
 *   1. `sexp`         reads the parenthesized text and produces a tree.
 *   2. `hddl` (here)  walks the tree and BUILDS Domain/Problem calling the
 *                     same API used by the HPDL grammar. It generates no
 *                     intermediate text nor parses anything again.
 *   3. `hpdl` (bison) the other frontend: writes into the same structures.
 *   4. core           Plan, agenda, causality, constraints... it only sees
 *                     Domain/Problem, so it does not depend on the input language.
 *
 * Consequence: an HDDL domain can use the engine native typing. They are not
 * needed, the `type_member_*` predicates that pandaPIparser introduces, which exist
 * only because the HPDL language does not allow declaring the type of the
 * local variables of a method.
 */

#ifndef HPDL_PARSER_HDDL_HH
#define HPDL_PARSER_HDDL_HH

#include <map>
#include <ostream>
#include <string>
#include <vector>

class Domain;
class Problem;

namespace hddl {

/// What the domain frontend leaves for the problem one.
struct DomainInfo {
    /// types for which `type_member_<type>` was declared
    std::vector<std::string> typeMembers;
    /// type hierarchy (type -> immediate supertype)
    std::map<std::string, std::string> typeParents;
    /// domain constants: (name, type)
    std::vector<std::pair<std::string, std::string> > constants;
    /// precondition of each serialized action (id -> s-expression), to be able to
    /// compile a :goal in the problem frontend
    std::vector<std::pair<int, std::string> > actionPreconditions;

    DomainInfo(void) {}
};

/// Accumulates the frontend messages and counts errors/warnings.
struct Diagnostics {
    std::ostream * out;
    std::string file;
    int errors;
    int warnings;

    explicit Diagnostics(std::ostream * o);

    void error(const std::string & msg);
    void warning(const std::string & msg);
};

/**
 * @brief Decides whether a text is HDDL and not HPDL.
 *
 * It looks at the structure, not the extension: `:hierarchy`/`:ordered-subtasks`/
 * `:method-preconditions` in the requirements, methods at the root of the domain,
 * `(:htn ...)` in the problem or `(:task ...)` without nested methods.
 */
bool looksLike(const std::string & text);

/**
 * @brief Fills `domain` from an HDDL domain.
 * @param text file content
 * @param origin file name (for the messages)
 * @param domain object already created by PAPI that will be filled
 */
bool loadDomain(const std::string & text, const std::string & origin, Domain * domain,
                Diagnostics * diag, DomainInfo * info);

/**
 * @brief Fills `problem` from an HDDL problem.
 * The domain must be loaded in the same PAPI.
 */
bool loadProblem(const std::string & text, const std::string & origin, Problem * problem,
                 Diagnostics * diag, const DomainInfo & info);

/**
 * @brief Reads a whole file. Returns false if it cannot open it.
 */
bool readWholeFile(const char * fileName, std::string * content);

} // namespace hddl

#endif
