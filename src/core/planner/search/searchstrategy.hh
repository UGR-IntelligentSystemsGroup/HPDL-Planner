#ifndef HPDL_SEARCH_SEARCHSTRATEGY_HH
#define HPDL_SEARCH_SEARCHSTRATEGY_HH

#include <string>
#include <vector>

class Plan;

/**
 * Search algorithm port (core/planner/search/).
 *
 * Plan::solve() initialises the state, the task network and the temporal
 * network, then hands the whole search over to the configured SearchStrategy:
 * the strategy decides which context to expand next, when to backtrack and
 * when the search is over. Branching inside one context (which task, method
 * or unification to try) is not part of this port: that is the Selector.
 *
 * Adapters:
 *  - DepthFirstSearch : the historical SIADEX search (default, dfssearch.hh)
 */
class SearchStrategy {
    public:
        virtual ~SearchStrategy(void) {}

        /** Short name for diagnostics and for --search ("dfs"). */
        virtual const char * name(void) const = 0;

        /** Runs the search over `plan`; true if it produced a solution. */
        virtual bool search(Plan * plan) = 0;
};

/**
 * Registry/factory of search strategies by name, same pattern as the loader
 * registry (input/modelloader.hh): the caller asks for a name and receives
 * the adapter heap-allocated; it owns it from then on.
 */
class SearchStrategies {
    public:
        /**
         * Creates the adapter registered under `name`, or 0 if no strategy
         * has that name. The caller owns the returned object.
         */
        static SearchStrategy * create(const std::string & name);

        /** Registered strategy names in listing order ("dfs" today). */
        static std::vector<std::string> names(void);
};

#endif
