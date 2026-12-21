#ifndef HPDL_SEARCH_SEARCHCONFIG_HH
#define HPDL_SEARCH_SEARCHCONFIG_HH

#include <string>

/**
 * Search configuration seam (core/planner/search/searchconfig.hh).
 *
 * Lightweight value object carrying the names of the search components and
 * the limits that used to be set field by field on Plan from main. It is the
 * single place the CLI (and future callers) describe "how to search"; the
 * defaults are the historical behaviour: dfs + lifo + zero (no guidance) and
 * no limits.
 *
 * The limits mirror the Plan flags of the same name (<= 0 means no limit, as
 * in the planner today). main.cpp still assigns them to the Plan flags to
 * keep every existing option byte-identical; SearchConfig is the seam future
 * callers (Python bindings, services) build instead of poking Plan fields.
 */
struct SearchConfig {
    /** Search algorithm name ("dfs"). */
    std::string strategy;
    /** Open-list discipline name ("lifo"); reserved for future strategies. */
    std::string frontier;
    /** Node-evaluation heuristic name ("zero"); reserved for future strategies. */
    std::string heuristic;
    /** FLAG_EXPANSIONS_LIMIT equivalent. */
    int expansions_limit;
    /** FLAG_DEPTH_LIMIT equivalent. */
    int depth_limit;
    /** FLAG_TLIMIT equivalent (seconds). */
    int time_limit;
    /** Verbosity level (-v). */
    int verbose;
    /** Print the decomposition tree (-t). */
    bool tree;

    SearchConfig(void)
        : strategy("dfs"), frontier("lifo"), heuristic("zero"),
          expansions_limit(0), depth_limit(0), time_limit(0),
          verbose(0), tree(false) {}
};

#endif
