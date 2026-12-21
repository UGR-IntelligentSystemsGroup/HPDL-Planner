#ifndef HPDL_SEARCH_DFS_SEARCH_HH
#define HPDL_SEARCH_DFS_SEARCH_HH

#include "core/planner/search/searchstrategy.hh"

/**
 * Default strategy: the historical SIADEX depth-first search.
 *
 * This is the loop that used to be Plan::mainLoop(), moved verbatim to an
 * adapter: same order of operations, same messages, same counters, same undo
 * discipline. It uses the context stack itself (Plan::stack) as its open
 * list, so the output is byte-identical to the pre-port planner.
 */
class DepthFirstSearch : public SearchStrategy {
    public:
        virtual const char * name(void) const { return "dfs"; }
        virtual bool search(Plan * plan);
};

#endif
