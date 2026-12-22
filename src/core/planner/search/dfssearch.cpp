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
    // tasknetwork->print(&cerr);
    // tasknetwork->printDebug(&cerr);
    // exit(EXIT_FAILURE);

    // IDs de tareas root
    if (FLAG_TREE) {
        *plan->errStream() << "Root:";
        for (int j = 0; j != (int) tasknetwork->tasklist.size(); j++) {
            *plan->errStream() << j << "-";
        }
    }

    // MODIFICACION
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
            // si se devuelve null, no hay nada mas que hacer en este
            // contexto. Se deshacen los cambios, y se vuelve al contexto
            // anterior.
            next = stack.back();
            // For the decomposition tree
            (void)stack_copy.back();

            stack.pop_back();
            // For the decomposition tree
            stack_copy.pop_back();

            if (stack.empty()) {
                //delete next;
                *plan->errStream() << "\n[Error]: Empty stack\n";
                PlanSearchAccess::currentPlan(plan).clear();
                return false;
            }
            // *plan->errStream() << "Deshaciendo (principal)...." << endl;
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
            // En otro caso se ha generado un nuevo contexto
            stack.push_back(next);
            // For the decomposition tree
            stack_copy.push_back(next);
            // Si en el siguiente contexto no hay tareas pendientes
            // significa que hemos alcanzado la condicion de fin
            if (next->agenda.empty()) {
                return true;
            }

            // Eliminar posibles duplicados en la agenda
            int inmediate = -1;
            for (unsigned int i = 0; i < next->agenda.size(); i++) {
                // buscar si alguna de las tareas que se encuentran en la agenda
                // son inmediate.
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
                        //*plan->errStream() << "BORRANDO VOY" << endl;
                        next->agenda.erase(next->agenda.begin() + j);
                    } else
                        j++;
                }
            }

            // Hay alguna inmediate
            if (inmediate != -1) {
                // Realizar una reestructuracion de la agenda en el contexto
                // actual. Esta reestructuracion garantiza que no se violen
                // las condiciones impuestas por las clausulas inmediate
                unsigned int i = 0;
                while (i < next->agenda.size()) {
                    // si la tarea e no es predecesora en la red de tareas
                    // a la inmediate es descartada para ser expandida
                    // en esta ronda.
                    if (!tasknetwork->before(next->agenda[i].first + 1,
                                next->agenda[inmediate].first + 1)) {
                        next->explored.push_back(next->agenda[i]);
                        next->agenda.erase(next->agenda.begin() + i);
                    } else
                        i++;
                }
                // si queda alguna tarea (ademas de la inmediate)
                // significa que esta debe ejecutarse antes que la inmediate
                // por lo tanto la inmediate es descartada en esta ronda.
                if (next->agenda.size() > 1) {
                    next->explored.push_back(next->agenda[inmediate]);
                    next->agenda.erase(next->agenda.begin() + inmediate);
                }
            } else {
                // garantizar que los puntos join se realizan correctamente
                // no permitiendo que se ejecute ninguna tarea antes de la
                // cuenta.
                // tasknetwork->printDebug(plan->errStream());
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
                            // si la tarea j se ejecuta antes que la i, la i es
                            // descartada en esta ronda
                            if (tasknetwork->before(b + 1, a + 1)) {
                                next->explored.push_back(next->agenda[i]);
                                //*plan->errStream() << "Borrado: " << *i << endl;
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
