#ifndef HPDL_SEARCH_PLANACCESS_HH
#define HPDL_SEARCH_PLANACCESS_HH

#include <ctime>
#include <vector>

#include "core/planner/stacknode.hh"

class Plan;
class StackNode;
class TaskNetwork;
class Domain;
class STP;

/**
 * Narrow accessor to Plan's search internals, for the search strategies in
 * core/planner/search/.
 *
 * Plan declares `friend class PlanSearchAccess` so the DFS adapter can run the
 * historical main loop from outside plan.cpp without making the whole Plan
 * public. Every accessor below is one of the few internals the loop needs;
 * nothing else of Plan is reachable through this header.
 */
class PlanSearchAccess {
    public:
        /** The context stack (Plan::stack): the DFS open list and the chain
         *  read by getContext()/getCurrentAgenda() during expansion. */
        static std::vector<StackNode *> & stack(Plan * plan);

        /** Copy of the stack kept for the decomposition tree (Plan::stack_copy). */
        static std::vector<StackNode *> & stackCopy(Plan * plan);

        /** The current task network (Plan::tasknetwork). */
        static TaskNetwork * taskNetwork(Plan * plan);

        /** The domain being solved (Plan::domain). */
        static const Domain * domain(Plan * plan);

        /** The temporal network, or 0 on non-temporal domains (Plan::stp). */
        static STP * stp(Plan * plan);

        /** The partial plan being built (Plan::plan). */
        static TPlan & currentPlan(Plan * plan);

        /** Empties the partial plan (Plan::plan.clear()). */
        static void clearPlan(Plan * plan);

        /** In-context expansion / backtracking step: Plan::solve(StackNode *).
         *  Returns the next context or 0 when this context is exhausted. */
        static StackNode * expand(Plan * plan, StackNode * context);

        /** Generated-node counter used by FLAG_EXPANSIONS_LIMIT (Plan::nodeCounter). */
        static int & nodeCounter(Plan * plan);

        /** Search start clock used by FLAG_TLIMIT (Plan::TSTART). */
        static clock_t startTime(Plan * plan);
};

#endif
