/**
 * Heuristic adapters (core/planner/search/heuristic.hh).
 *
 * Only the zero heuristic exists: the default search is depth-first and does
 * not order nodes by any estimate. The port is the seam an informed strategy
 * (best-first, IDA*) plugs into.
 */
#include "core/planner/search/heuristic.hh"

using namespace std;

double ZeroHeuristic::evaluate(const Plan * plan, const StackNode * context) const
{
    (void) plan;
    (void) context;
    return 0.0;
}

Heuristic * Heuristics::create(const string & name)
{
    if (name == "zero")
        return new ZeroHeuristic();
    return 0;
}

vector<string> Heuristics::names(void)
{
    vector<string> out;
    out.push_back("zero");
    return out;
}
