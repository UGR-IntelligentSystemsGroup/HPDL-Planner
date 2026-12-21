/**
 * Narrow accessor to Plan's search internals (core/planner/search/planaccess.hh).
 *
 * The only class that uses it is the DFS adapter; Plan friends this class so
 * the loop lives in search/dfssearch.cpp instead of plan.cpp.
 */
#include "core/planner/search/planaccess.hh"
#include "core/planner/plan.hh"
#include "core/planner/stacknode.hh"

vector<StackNode *> & PlanSearchAccess::stack(Plan * plan)
{
    return plan->stack;
}

vector<StackNode *> & PlanSearchAccess::stackCopy(Plan * plan)
{
    return plan->stack_copy;
}

TaskNetwork * PlanSearchAccess::taskNetwork(Plan * plan)
{
    return plan->tasknetwork;
}

const Domain * PlanSearchAccess::domain(Plan * plan)
{
    return plan->domain;
}

STP * PlanSearchAccess::stp(Plan * plan)
{
    return plan->stp;
}

TPlan & PlanSearchAccess::currentPlan(Plan * plan)
{
    return plan->plan;
}

void PlanSearchAccess::clearPlan(Plan * plan)
{
    plan->plan.clear();
}

StackNode * PlanSearchAccess::expand(Plan * plan, StackNode * context)
{
    return plan->solve(context);
}

int & PlanSearchAccess::nodeCounter(Plan * plan)
{
    return plan->nodeCounter;
}

clock_t PlanSearchAccess::startTime(Plan * plan)
{
    return plan->TSTART;
}
