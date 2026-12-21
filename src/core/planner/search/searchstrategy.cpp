/**
 * Search strategy registry (core/planner/search/searchstrategy.hh).
 *
 * Add an algorithm by implementing SearchStrategy and adding it to the list
 * in SearchStrategies::create() (and its name to SearchStrategies::names()).
 */
#include "core/planner/search/searchstrategy.hh"
#include "core/planner/search/dfssearch.hh"

using namespace std;

SearchStrategy * SearchStrategies::create(const string & name)
{
    if (name == "dfs")
        return new DepthFirstSearch();
    return 0;
}

vector<string> SearchStrategies::names(void)
{
    vector<string> out;
    out.push_back("dfs");
    return out;
}
