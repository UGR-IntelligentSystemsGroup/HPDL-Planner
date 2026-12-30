/**
 * DepthFirstSearch: the historical Plan::mainLoop() extracted into a
 * SearchStrategy adapter.
 *
 * The loop body is the one Plan::mainLoop() used to run, with the Plan
 * internals it touched reached through PlanSearchAccess (the only friend of
 * Plan declared for this purpose). It was moved without changing the order of
 * operations, the messages, the counters or the undo discipline, so the plan
 * and the stderr trace are byte-identical to the pre-port planner.
 *
 * Choice about Frontier: this loop keeps using Plan::stack (a vector) as its
 * open list instead of a LifoFrontier. Plan::stack is not just the open list:
 * getContext()/getCurrentAgenda() read it during expansion and it is the
 * context chain that has to stay in step with tasknetwork and stp, so
 * swapping it for an opaque frontier would duplicate that state. The Frontier
 * port exists (frontier.hh) with a LifoFrontier adapter for future
 * algorithms.
 */
#include "core/planner/search/dfssearch.hh"
#include "core/planner/search/planaccess.hh"
#include "core/planner/plan.hh"
#include "core/planner/stacknode.hh"
#include "core/domain/domain.hh"
#include "core/htn/tasknetwork.hh"
#include "core/engine/engine.hh"
#include "core/common/termTable.hh"
#include "core/common/constants.hh"
#include "core/common/clock.hh"

using namespace std;

bool DepthFirstSearch::search(Plan * plan)
{
    vector<StackNode *> & stack = PlanSearchAccess::stack(plan);
    vector<StackNode *> & stack_copy = PlanSearchAccess::stackCopy(plan);
    TaskNetwork * tasknetwork = PlanSearchAccess::taskNetwork(plan);
    const Domain * domain = PlanSearchAccess::domain(plan);
    STP * stp = PlanSearchAccess::stp(plan);
    int & nodeCounter = PlanSearchAccess::nodeCounter(plan);

    const int FLAG_EXPANSIONS_LIMIT = plan->FLAG_EXPANSIONS_LIMIT;
    const int FLAG_TLIMIT = plan->FLAG_TLIMIT;
    const int FLAG_VERBOSE = plan->FLAG_VERBOSE;
    const bool FLAG_TREE = plan->FLAG_TREE;
    const clock_t TSTART = PlanSearchAccess::startTime(plan);

    StackNode * next;

    // Root task IDs, in the order the decomposition tree expands them (a
    // linearization of the ordering of the initial task network)
    if (FLAG_TREE) {
        *plan->errStream() << "Root:";
        const vector<int> & roots = plan->getRootOrder();
        for (size_t j = 0; j != roots.size(); j++) {
            *plan->errStream() << roots[j] << "-";
        }
    }

    stack_copy = stack;

    while (!stack.empty()) {
        if (FLAG_EXPANSIONS_LIMIT > 0 && nodeCounter >= FLAG_EXPANSIONS_LIMIT) {
            *plan->errStream() << "Limit number of expansions reached: "
                << FLAG_EXPANSIONS_LIMIT << "/" << nodeCounter << endl;
            break;
        }
        if (FLAG_TLIMIT > 0 && FLAG_TLIMIT < ((clock() - TSTART) * 1.0)
                / (CLOCKS_PER_SEC * 1.0)) {
            *plan->errStream() << "Timeout: Maximun amount of time consumed: "
                << FLAG_TLIMIT << endl;
            break;
        }
        if (!(next = PlanSearchAccess::expand(plan, stack.back()))) {
            // if null is returned, there is nothing more to do in this
            // context. The changes are undone, and we go back to the previous
            // context.
            next = stack.back();
            // For the decomposition tree
            (void)stack_copy.back();

            stack.pop_back();
            // For the decomposition tree
            stack_copy.pop_back();

            if (stack.empty()) {
                *plan->errStream() << "\n[Error]: Empty stack\n";
                PlanSearchAccess::currentPlan(plan).clear();
                return false;
            }
            if ((int) (plan->getEngine()->getTermTable()->variables.size() - next->ttsize)
                    > LIMIT_GARBAGE)
                plan->getEngine()->getTermTable()->performGarbageCollection(next->ttsize);
            if (!domain->isTimed()) {
                next->undo(tasknetwork, &PlanSearchAccess::currentPlan(plan));
            }
            else {
                next->undo(tasknetwork, &PlanSearchAccess::currentPlan(plan), stp);
            }
            delete next;
        } else {
            // Otherwise a new context has been generated
            stack.push_back(next);
            // For the decomposition tree
            stack_copy.push_back(next);
            // If in the next context there are no pending tasks
            // it means we have reached the end condition
            if (next->agenda.empty()) {
                return true;
            }

            // Eliminar posibles duplicados en la agenda
            int inmediate = -1;
            for (unsigned int i = 0; i < next->agenda.size(); i++) {
                // look for whether any of the tasks in the agenda
                // is inmediate.
                if (tasknetwork->isInmediate(next->agenda[i].first)) {
                    if (inmediate == -1) {
                        inmediate = i;
                    }
                    else if (next->agenda[inmediate].first > next->agenda[i].first) {
                        inmediate = i;
                    }
                }
                for (unsigned int j = 0; j != next->agenda.size();) {
                    if (i != j && next->agenda[i].first
                            == next->agenda[j].first) {
                        next->agenda.erase(next->agenda.begin() + j);
                    } else
                        j++;
                }
            }

            // Hay alguna inmediate
            if (inmediate != -1) {
                // Perform a restructuring of the agenda in the current
                // context. This restructuring guarantees that the conditions
                // imposed by the inmediate clauses are not violated
                unsigned int i = 0;
                while (i < next->agenda.size()) {
                    // if task e is not a predecessor in the task network
                    // of the inmediate it is discarded from being expanded
                    // in this round.
                    if (!tasknetwork->before(next->agenda[i].first + 1,
                                next->agenda[inmediate].first + 1)) {
                        next->explored.push_back(next->agenda[i]);
                        next->agenda.erase(next->agenda.begin() + i);
                    } else
                        i++;
                }
                // if any task remains (besides the inmediate)
                // it means that it must be executed before the inmediate
                // therefore the inmediate is discarded in this round.
                if (next->agenda.size() > 1) {
                    next->explored.push_back(next->agenda[inmediate]);
                    next->agenda.erase(next->agenda.begin() + inmediate);
                }
            } else {
                // guarantee that join points are performed correctly
                // by not allowing any task to be executed before the
                // count.
                unsigned int i = 0;
                int a, b;
                bool borrada;
                while (i < next->agenda.size()) {
                    borrada = false;
                    for (unsigned int j = 0; j < next->agenda.size()
                            && !borrada; j++) {
                        a = next->agenda[i].first;
                        b = next->agenda[j].first;
                        if (a != b)
                            // if task j is executed before task i, i is
                            // discarded in this round
                            if (tasknetwork->before(b + 1, a + 1)) {
                                next->explored.push_back(next->agenda[i]);
                                next->agenda.erase(next->agenda.begin() + i);
                                borrada = true;
                            }
                    }
                    if (!borrada)
                        i++;
                }
            }
        }
    }
    return false;
}
