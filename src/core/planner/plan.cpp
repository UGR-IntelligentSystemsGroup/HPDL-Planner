#include "core/planner/plan.hh"
#include <string>
#include <iostream>
#include <math.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <random>
#include "core/domain/problem.hh"
#include "core/domain/domain.hh"
#include "core/planner/causalTable.hh"
#include "core/lang/function.hh"
#include "core/debug/debugger.hh"
#include "core/lang/effects/timeLineLitEffect.hh"
#include "core/undo/undoARLiteralState.hh"
#include "output/xmlwriter.hh"
#include "core/planner/search/dfssearch.hh"
#include "core/planner/search/frontier.hh"
#include "core/planner/search/heuristic.hh"
#include "core/planner/search/searchconfig.hh"

#ifdef USE_AC3
#include "core/constraints/tcnm-ac3.hh"
#endif

using namespace std;

extern int TU_Transform[6];

// URBG for std::shuffle backed by rand(): srand(seed) in main.cpp keeps
// controlling the method order of :random compound tasks.
struct RandURBG {
    using result_type = unsigned int;
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return RAND_MAX; }
    result_type operator()() { return (result_type)rand(); }
};

// Exception thrown when an error occurs in the temporal constraint network
class Temporal_Exception: public exception {
    virtual const char* what() const noexcept {
        return "STN Exception";
    }
} TException;

Plan::Plan(Engine * e, const Domain * domain, const Problem * problem) : SessionObject(e) {
    // Initialise the data structures.
    assert(domain != 0);
    assert(problem != 0);
    this->domain = domain;
    this->problem = problem;

    state = 0;
    tasknetwork = 0;
    termtable = 0;
    stp = 0;
    select = 0;
    // Default search: the historical DFS, owned by the Plan until replaced.
    searchstrategy = new DepthFirstSearch();
    frontier = 0;
    heuristic = 0;
    schedule = 0;
    XML_TFORMAT = problem->TFORMAT;
    FLAG_VERBOSE = 0;
    FLAG_EXPANSIONS_LIMIT = 0;
    FLAG_DEPTH_LIMIT = 0;
    FLAG_TLIMIT = 0;
    hasplan = false;
}
;

Plan::~Plan(void) {
    reset();
    if (searchstrategy)
        delete searchstrategy;
    if (frontier)
        delete frontier;
    if (heuristic)
        delete heuristic;
    searchstrategy = 0;
    frontier = 0;
    heuristic = 0;
}
;

void Plan::setSearchStrategy(SearchStrategy * s) {
    if (searchstrategy == s)
        return;
    if (searchstrategy)
        delete searchstrategy;
    searchstrategy = s;
}


void Plan::setFrontier(Frontier * f) {
    if (frontier == f)
        return;
    if (frontier)
        delete frontier;
    frontier = f;
}


void Plan::setHeuristic(Heuristic * h) {
    if (heuristic == h)
        return;
    if (heuristic)
        delete heuristic;
    heuristic = h;
}


bool Plan::configureSearch(const SearchConfig & cfg) {
    // Resolve every name before touching the plan: an unknown name leaves
    // the current configuration intact.
    SearchStrategy * s = SearchStrategies::create(cfg.strategy);
    if (!s)
        return false;
    Frontier * f = Frontiers::create(cfg.frontier);
    if (!f) {
        delete s;
        return false;
    }
    Heuristic * h = Heuristics::create(cfg.heuristic);
    if (!h) {
        delete s;
        delete f;
        return false;
    }
    setSearchStrategy(s);
    setFrontier(f);
    setHeuristic(h);
    FLAG_EXPANSIONS_LIMIT = cfg.expansions_limit;
    FLAG_DEPTH_LIMIT = cfg.depth_limit;
    FLAG_TLIMIT = cfg.time_limit;
    FLAG_VERBOSE = cfg.verbose;
    FLAG_TREE = cfg.tree;
    return true;
}

void Plan::reset(void) {
    for_each(stack.begin(), stack.end(), Delete<StackNode> ());
    if (tasknetwork)
        delete tasknetwork;
    if (state)
        delete state;
    if (stp)
        delete stp;
    if (state)
        delete state;
    if (schedule)
        delete schedule;
    schedule = 0;
    plan.clear();
    state = 0;
    tasknetwork = 0;
    stp = 0;
    nodeCounter = 0;
    mCounter = 0;
    eCounter = 0;
    hasplan = false;
}
;

void Plan::init(void) {
    assert(domain != 0);
    assert(problem != 0);
    reset();
    // Tell the engine that I am the plan currently being executed
    engine->setCurrentPlan(this);
    // Create the initial state
    state = problem->getInitialState()->clone();
    // Initialise the context stack
    stack.push_back(new StackNode(engine));
    // Copy the goal task network
    tasknetwork = problem->getInitialGoal()->clone();
    // Root tasks in the order the decomposition tree prints them (a
    // linearization of the ordering of the goal network)
    rootOrder = tasknetwork->printOrder();
    for (int j = 0; j < tasknetwork->getNumOfNodes(); j++) {
        if (find(rootOrder.begin(), rootOrder.end(), j) == rootOrder.end())
            rootOrder.push_back(j);
    }
    // initialise the agenda
    tasknetwork->initializeAgenda(&(stack.front()->agenda), -1);
}
;


int Plan::deleteFromState(int id, const KeyList * params) {
    ISTable_mrange range = state->getModificableRange(id);
    isit j;
    while ((j = find_if(range.first, range.second, EqualLit(params)))
            != range.second) {
        if ((*j).second->isLEffect()) {
            state->deleteLiteral(j);
        }
    }
    return 0;
}

int Plan::deleteFromState(const Literal * l) {
    ISTable_mrange r = state->getModificableRange(l->getId());
    isit i, e = r.second;
    // the literal of the undo entry is the one to remove: another literal
    // with the same predicate and arguments can be in the state at the same
    // time (an effect that deletes and adds the same fact, or a deleted one
    // put back by an earlier undo) and deleting that one would leave the
    // undo entry's literal in the state for its destructor to free
    for (i = r.first; i != e; i++)
        if ((*i).second == l) {
            state->deleteLiteral(i);
            return 0;
        }
    for (i = r.first; i != e; i++)
        if (unify(engine, l->getParameters(), (*i).second->getParameters())) {
            if (l->getPol() == (*i).second->getPol()) {
                state->deleteLiteral(i);
                return 0;
            }
        }
    return -1;
}
;

int Plan::addToState(Literal * l) {
    state->addLiteral(l);
    return 0;
}
;

struct PrintUndoElementln {
    ostream * os;
    PrintUndoElementln(ostream * o) {
        os = o;
    }
    ;

    void operator()(const UndoElement * u) const {
        *os << "(ccc) ";
        if (u->isUndoChangeValue()) {
            Function * f = (Function *) (((UndoChangeValue *) u)->target);
            *os << "Changing value: ";
            f->printL(os, 0);
        } else
            u->print(os);
        *os << endl;
    }
    ;
};

struct MarkParent {
    /**
     * WARNING!! t should be a compound task.
     */
    MarkParent(Task * t, Method * m) {
        task = (CompoundTask *) t;
        met = m;
    }
    ;

    void operator()(Task * t) const {
        t->setParent(task);
        t->setParentMethod(met);
    }
    ;

    CompoundTask * task;
    Method * met;
};

bool Plan::solve(void) {
    init();

    c1.Start();
    c2.Start();
    c3.Start();
    TSTART = clock();

    if (FLAG_VERBOSE) {
        *errStream() << "(*** " << stack.size()
            << " ***) Initializating planning process..." << endl;
    }

#ifdef PYTHON_FOUND
    if(FLAG_VERBOSE)
    {
        *errStream() << "(*** " << stack.size() << " ***) Initializating python..." << endl;
    }
    engine->getAPI()->wpython.execQueue();
#endif

    // If the agenda is empty we have to carry out the empty task
    // network. We are done
    if (stack.back()->agenda.empty()) {
        hasplan = true;
        return true;
    }

    // initialise the temporal network if necessary
    if (domain->isTimed()) {
        stp = new STP();
#ifdef __tcnm3
        if(FLAG_VERBOSE)
            *errStream() << "(***) Using AC3" << endl;
#endif
        // start point
        stp->InsertTPoint();
        // end point
        stp->InsertTPoint();
        // make the end of the plan always come after the start
        stp->AddTConstraint2(0, 1, 0, POS_INF);

    }

    // The search algorithm is a port (core/planner/search/searchstrategy.hh);
    // the default adapter is the historical depth-first search.
    if (!searchstrategy) {
        searchstrategy = new DepthFirstSearch();
    }
    if (!searchstrategy->search(this)) {
        c1.Stop();
        c2.Stop();
        c3.Stop();
        TEND = clock();
        plan.clear();
        return false;
    } else {
        // Numbering of the tasks in the decomposition tree of `-t`.
        //
        // The engine numbers tasks by append order (which is the task list
        // order), but a method's tasks are printed in the order of its network
        // tree, a linearization of its ordering: when the two differ (HDDL
        // :subtasks with a :ordering, or a [ ] parallel network) the ids of a
        // method's children are permuted so that the tree, the `Lista de
        // tareas` and the `Root:` line enumerate the tasks in the same order.
        // The plan is not changed, only the ids written.
        vector<int> printed;
        int nTasks = tasknetwork->getNumOfNodes();
        printed.resize(nTasks);
        for (int k = 0; k < nTasks; k++)
            printed[k] = k;
        if (FLAG_TREE) {
            for (int i = 0; i < (int) stack_copy.size(); i++) {
                int mpos = stack_copy.at(i)->mpos;
                if (mpos == -1 || stack_copy.at(i)->explored.empty())
                    continue;
                if (i + 1 >= (int) stack_copy.size())
                    continue;
                TaskNetwork * mn = stack_copy.at(i)->methods->at(mpos)->getTaskNetwork();
                int s = mn ? mn->getNumOfNodes() : 0;
                // the tasks of the expansion were appended at the old size of
                // the context it created (the next entry of stack_copy)
                int offset = stack_copy.at(i + 1)->oldsize;
                if (s <= 0 || offset < 0 || offset + s > nTasks)
                    continue;
                vector<int> order = mn->printOrder();
                vector<char> assigned(s, 0);
                int next = 0;
                for (size_t k = 0; k < order.size(); k++) {
                    int idx = order[k];
                    if (idx < 0 || idx >= s || assigned[idx])
                        continue;
                    assigned[idx] = 1;
                    printed[offset + idx] = offset + next;
                    next++;
                }
                for (int idx = 0; idx < s; idx++) {
                    if (assigned[idx])
                        continue;
                    assigned[idx] = 1;
                    printed[offset + idx] = offset + next;
                    next++;
                }
            }
        }
        // For the Decomposition Tree
        for (int i=0; i<stack_copy.size(); i++) {
            int mpos = stack_copy.at(i)->mpos;
            int explored_size = stack_copy.at(i)->explored.size();

            // There are still garbage tasks at the end, it can be checked with explored
            if (explored_size > 0) {
                if (FLAG_TREE) {
                    *errStream() << "\n===" << endl;

                    *errStream() 
                        << "Tarea:"
                        << printed[stack_copy.at(i)->explored.at(explored_size-1).first]
                        << endl;
                }
                    
                // If it is not a primitive
                if (FLAG_TREE) {
                    if (mpos != -1) {    
                        *errStream() << endl;
                        stack_copy.at(i)->methods->at(mpos)->print(errStream());
                    }
                }
            }
        }        

        if (FLAG_TREE) {
            *errStream() << "\n===" << endl;
            for (int i=0; i<stack_copy.size(); i++) {
                int mpos = stack_copy.at(i)->mpos;
                int explored_size = stack_copy.at(i)->explored.size();

                // There are still garbage tasks at the end, it can be checked with explored
                if (explored_size > 0) {
                    // If there are unifications (>=)
                    if (stack_copy.at(i)->unif >= 0) {
                        Unifier * uf = stack_copy.at(i)->utable->getUnifierAt(stack_copy.at(i)->unif);
                        vSubstitutions substitutions = uf->substitutions;
                        
                        if (substitutions.size() > 0) {
                            uf->printUnifications(errStream());
                        }
                    }
                }
            }
            *errStream() << "===" << endl;
        
            tasknetwork->printDebug(errStream(), printed);
            *errStream() << "###" << endl;
        }

        c1.Stop();
        c2.Stop();
        c3.Stop();
        TEND = clock();
        hasplan = true;
        return true;
    }
}

// Cycle pruning in the decomposition tree.
//
// Checks whether task 'th' - the one to be expanded - is identical (same
// declared task identifier and same arguments) to any of its
// ancestors in the branch being explored AND the state has not changed
// since that ancestor was expanded.
//
// The first avoids infinite recursion when the method calls itself
// without making progress (e.g. m-drive-to-via of Transport); the second is
// what lets the legitimate recursion of an HTN task live on, one that models an
// iterative procedure: the task repeats with the same arguments, but
// between one iteration and the next actions have been executed and the state is no
// longer the same. Pruning only happens when task, arguments and state match: there the
// decomposition is exactly the same one already attempted.
//
// The ancestor chain is walked with Task::getParent(), which points to the
// task of the method that generated the current one; for each link the
// already instantiated instance is compared (getParentHeader(), with settled arguments).

// State fingerprint: 64-bit FNV-1a over the literals of the state
// table, sorted so that it does not depend on the bucket iteration order.
static unsigned long long stateFingerprint(State * st) {
    const unsigned long long FNV_OFFSET = 1469598103934665603ULL;
    const unsigned long long FNV_PRIME = 1099511628211ULL;
    ISTable * table = st->getLiteralTable();
    vector<unsigned long long> parts;
    parts.reserve(table->size());
    for (ISTable::iterator it = table->begin(); it != table->end(); ++it) {
        const Literal * lit = it->second;
        unsigned long long h = FNV_OFFSET;
        h ^= (unsigned long long)((unsigned int)lit->getId());
        h *= FNV_PRIME;
        const KeyList * ps = lit->getParameters();
        h ^= (unsigned long long)((unsigned int)ps->size());
        h *= FNV_PRIME;
        for (KeyList::const_iterator k = ps->begin(); k != ps->end(); ++k) {
            h ^= (unsigned long long)((unsigned int)k->first);
            h *= FNV_PRIME;
            unsigned int bits = 0;
            memcpy(&bits, &(k->second), sizeof(bits));
            h ^= (unsigned long long)bits;
            h *= FNV_PRIME;
        }
        parts.push_back(h);
    }
    sort(parts.begin(), parts.end());
    unsigned long long total = FNV_OFFSET;
    for (size_t i = 0; i < parts.size(); i++) {
        total ^= parts[i];
        total *= FNV_PRIME;
    }
    return total;
}

static bool isRepeatedInBranch(const Task * th, unsigned long long currentState) {
    const KeyList * params = th->getParameters();
    const Task * p = th->getParent();
    // Safety bound in case the ancestor chain were corrupted
    for (int guard = 0; p != 0 && guard < 100000; guard++) {
        const TaskHeader * instance = p->getParentHeader();
        if (instance != 0 && instance != th
                && instance->getId() == th->getId()
                && *(instance->getParameters()) == *params) {
            // Without a recorded fingerprint (ancestor not expanded by selectTask)
            // the usual conservative pruning is kept.
            if (!instance->hasExpansionState()
                    || instance->getExpansionState() == currentState)
                return true;
        }
        if (p != th && p->getId() == th->getId()
                && *(p->getParameters()) == *params) {
            if (!p->hasExpansionState()
                    || p->getExpansionState() == currentState)
                return true;
        }
        p = p->getParent();
    }
    return false;
}

// This function returns tasks to expand, returning one of the possible ones
// each time it is called. If there are no more possibilities it returns 0.
//
// Internally it uses the data structures context->taskid and context->offspring.
// The function takes care of (allocating/freeing) memory as convenient.
// It is assumed that in the last call (when it returns 0) all the memory used
// by its structures has been freed.
//
bool Plan::selectTask(StackNode * context) {

    if (domain->isTimed())
        context->undoSTP(stp);

    // There are methods left to explore
    // we let their unifications be generated
    if (context->methods)
        return true;

    if (context->offspring) {
        // there are things in the data structure, we remove the last task
        // that was used and undo its possible modifications

        // undo the unifications and substitutions caused by the
        // use of the task
        context->undoTaskSelection(context->task);
        context->undoCLchanges();

        // get rid of the last used task
        context->removeTask(context->task);
        context->task = -1;

        if (context->offspring->empty()) {
            delete context->offspring;
            context->offspring = 0;

            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) FAIL!!: No more candidate tasks." << endl;
        }
    }

    // if there are no generated tasks we generate them if there are still things pending in the agenda
    while (!context->offspring) {
        if (FLAG_VERBOSE)
            *errStream() << "(*** " << stack.size()
                << " ***) Selecting task to expand from agenda." << endl;

        // Take from the agenda one of the possible alternatives we can expand
        if (context->agenda.empty()) {
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) FAIL!!: Agenda is empty." << endl;
            return false;
        }

        if (context->backtrack) {
            // Check that the task chosen earlier was permutable
            VAgenda::iterator f;
            f = find_if(context->explored.begin(), context->explored.end(),
                    EQPAIRFIRST<int, bool> (context->taskid));
            if ((*f).second) {
                // we have got here through a backtracking
                // remove from the agenda those tasks that are not
                // permutable (they have the backtracking bit set to 1)
                if (context->agenda.empty()) {
                    if (FLAG_VERBOSE)
                        *errStream() << "(### " << stack.size()
                            << " ###) FAIL!!: No more permutable tasks."
                            << endl;
                    return false;
                }
            } else {
                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: No more permutable tasks."
                        << endl;
                return false;
            }
        }

        // @!@ Backtracking Point 1. Selection from the agenda of the next "unordered"
        // task to expand.
        stage = SelectAgenda;
        context->taskid = select->selectFromAgenda(this);

        Task * father = tasknetwork->getModificableTask(context->taskid);

        // remove the selected task from the agenda
        VAgenda::iterator bit = context->agenda.begin(), finded;
        finded = find_if(bit, context->agenda.end(), EQPAIRFIRST<int, bool> (
                    context->taskid));
        context->explored.push_back(context->agenda[distance(bit, finded)]);
        context->agenda.erase(bit + distance(bit, finded));
        if (FLAG_VERBOSE == 3) {
            *errStream() << "(ccc) Removing a task from agenda:" << endl;
            *errStream() << "(ccc) New agenda:" << endl;
            for (VAgenda::iterator n = context->agenda.begin(); n
                    != context->agenda.end(); n++)
                *errStream() << " [" << (*n).first << "," << (*n).second << "]"
                    << endl;
            *errStream() << endl;
        }
        context->backtrack = true;

        if (father->isTaskHeader()) {
            TaskHeader * thfather = (TaskHeader *) father;
            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size() << " ***) Expanding: ["
                    << context->taskid << "] ";
                if (FLAG_VERBOSE > 1)
                    thfather->print(errStream());
                else
                    thfather->printHead(errStream());
                *errStream() << endl;
            }

            // Cycle pruning: if this task repeats an ancestor of the branch with
            // the same state it is not expanded. It is treated like a task without
            // candidates, so that the loop picks another task from the agenda.
            unsigned long long hereState = stateFingerprint(state);
            if (isRepeatedInBranch(thfather, hereState)) {
                if (FLAG_VERBOSE) {
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: Task already expanded in this"
                        << " branch (cycle)." << endl;
                }
                context->offspring = 0;
                continue;
            }

            // The state in which it is expanded is saved: the descendants
            // compare against it so as not to confuse progress with a cycle.
            thfather->setExpansionState(hereState);

            // we get the tasks of the domain that unify with the task
            // definition in the task network.
            context->offspring = domain->getUnifyTask(thfather,
                    &(context->undoTask));

            if (context->offspring->empty()) {
                delete context->offspring;
                context->offspring = 0;

                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: No candidate tasks." << endl;
            }
        } else if (father->isPrimitiveTask()
                && ((PrimitiveTask *) father)->getInline()) {
            context->offspring = new vector<Task *> ;
            context->offspring->push_back(father);
        } else {
            *errStream() << "Runtime error: Triying to expand an expanded task!."
                << endl;
            exit(EXIT_FAILURE);
        }
    } // of the while loop

    // It is assumed that after the previous ifs there is "something" in the context->offspring structure
    if (FLAG_VERBOSE) {
        *errStream() << "(*** " << stack.size()
            << " ***) Selecting a candidate task." << endl;
    }

    vector<Task *> * v = context->offspring;
    vector<string> * vs = 0;

    if (FLAG_VERBOSE || FLAG_DEBUG) {
        if (FLAG_DEBUG)
            vs = new vector<string> ;

        if (FLAG_VERBOSE)
            *errStream() << "(*** " << stack.size() << " ***) Found: "
                << context->offspring->size() << " candidates (left)."
                << endl;
        for (int c = 0; c < (int) v->size(); c++) {
            if (FLAG_VERBOSE > 1) {
                *errStream() << "      [" << c << "] ";
                (*v)[c]->printHead(errStream());
            }
            if (FLAG_DEBUG) {
                ostringstream os;
                (*v)[c]->print(&os);
                vs->push_back(os.str());
            }
        }

        if (FLAG_DEBUG)
            debugger->setOptions(vs);
    }

    // @!@ Backtracking Point 2. Among the different expansion possibilities for
    // the selected task we choose one
    stage = SelectTask;
    context->task = select->selectTask(this);

    if (vs) {
        delete vs;
        vs = 0;
    }

    return true;
}

bool Plan::selectUnification(StackNode * context) {
    if (context->intervals && !context->intervals->empty()) {
        // go forward again while there are things left in the tl
        if ((context->tcnpos = searchTimeLine(context, *(context->intervals),
                        context->tcnpos)) != -1) {
            if (FLAG_VERBOSE)
                *errStream() << "(*** " << stack.size()
                    << " ***) New time-line slot: " << context->tcnpos
                    << " from " << context->intervals->size() << "."
                    << endl;
            return true;
        }
        if (FLAG_VERBOSE)
            *errStream() << "(### " << stack.size()
                << " ###) FAIL!!: No more slots in time-line." << endl;
        delete context->intervals;
        context->intervals = 0;
    }

    if (domain->isTimed())
        context->undoSTP(stp);

    if (context->offspring == 0 || context->task == -1)
        return false;

    // if there are no pending unifications left, another task has to be selected
    // from the available ones
    Task * t = (*(context->offspring))[context->task];

    if (context->utable) {
        context->undoCLchanges();
        context->undoApplyUnification();

        context->utable->erase(context->unif);
        context->unif = -1;
        if (context->utable->isEmpty()) {
            delete context->utable;
            context->utable = 0;
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) FAIL!!: No more unifications." << endl;
            return false;
        }
    }

    else if (!context->utable) {
        if (t->isPrimitiveTask()) {
            // we generate the unifications
            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size() << " ***) Solving action:"
                    << endl;
                if (FLAG_VERBOSE > 1)
                    t->print(errStream(), 0);
                else
                    t->printHead(errStream());
            }
            PrimitiveTask * pt = (PrimitiveTask *) t;
            if (pt->getPrecondition()) {
                if (pt->isInline()) {
                    if (context->done) {
                        if (FLAG_VERBOSE)
                            *errStream() << "(### " << stack.size()
                                << " ###) FAIL!!: No unifications." << endl;
                        context->utable = 0;
                        context->done = false;
                        return false;
                    } else {
                        context->utable = pt->getPrecondition()->getUnifiers(
                                state, 0, true, 0);

                        if (!context->utable || context->utable->isEmpty()) {
                            context->done = true;
                            if (FLAG_VERBOSE)
                                *errStream() << "(### " << stack.size()
                                    << " ###) FAIL!!: No unifications."
                                    << endl;
                            if (context->utable)
                                delete context->utable;
                            context->utable = 0;
                            return false;
                        }
                    }
                } else {
                    context->utable = pt->getPrecondition()->getUnifiers(state,
                            0, true, 0);

                    if (!context->utable || context->utable->isEmpty()) {
                        if (FLAG_VERBOSE)
                            *errStream() << "(### " << stack.size()
                                << " ###) FAIL!!: No unifications." << endl;
                        if (context->utable)
                            delete context->utable;
                        context->utable = 0;
                        return false;
                    }
                }
            } else {
                if (context->done) {
                    if (FLAG_VERBOSE)
                        *errStream() << "(### " << stack.size()
                            << " ###) FAIL!!: No unifications." << endl;
                    context->utable = 0;
                    context->done = false;
                    return false;
                } else {
                    context->done = true;
                    context->utable = 0;
                }
            }
        } else if (t->isCompoundTask()) {
            // if it is a compound task
            CompoundTask * ct = (CompoundTask *) t;

            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size()
                    << " ***) Selecting a method to expand from compound task."
                    << endl;
                *errStream() << "      ";
                ct->printHead(errStream());
            }

            if (!context->methods) {
                // this is the first time we get here
                // the list of methods is generated...
                context->methods = new VMethods;
                methodcit em, j;
                em = ct->getEndMethod();
                for (j = ct->getBeginMethod(); j != em; j++) {
                    context->methods->push_back((*j));
                }
                if (ct->isRandom()) {
                    // reorder the methods randomly
                    std::shuffle(context->methods->begin(),context->methods->end(),RandURBG());
                }
            } else
                context->methods->erase(context->methods->begin()
                        + context->mpos);

            if (context->methods->empty()) {
                delete context->methods;
                context->methods = 0;
                context->mpos = -1;

                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: No more methods to expand."
                        << endl;
                return false;
            }

            vector<Method *> * vm = context->methods;

            vector<string> * vs = 0;
            if (FLAG_VERBOSE || FLAG_DEBUG) {
                if (FLAG_DEBUG)
                    vs = new vector<string> ;

                if (FLAG_VERBOSE)
                    *errStream() << "(*** " << stack.size() << " ***) Found: "
                        << vm->size() << " methods to expand (left)."
                        << endl;
                for (int c = 0; c < (int) vm->size(); c++) {
                    if (FLAG_VERBOSE > 1) {
                        *errStream() << "      [" << c << "] " << endl;
                        (*vm)[c]->print(errStream(), 6);
                        *errStream() << endl;
                    } else {
                        *errStream() << "      [" << c << "] "
                            << (*vm)[c]->getName() << endl;
                    }
                    if (FLAG_DEBUG) {
                        ostringstream os;
                        (*vm)[c]->print(&os);
                        vs->push_back(os.str());
                    }
                }

                if (FLAG_DEBUG)
                    debugger->setOptions(vs);
            }

            // @!@ Backtracking Point 3. Among the different methods
            // we select one
            stage = SelectMethod;
            context->mpos = select->selectMethod(this);

            if (vs) {
                delete vs;
                vs = 0;
            }

            Method * m = (*vm)[context->mpos];

            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size()
                    << " ***) Expanding method: " << m->getName() << endl;
            }

            // Check whether there is a pending undo
            context->undoTaskSelection(context->task);
            for_each(context->undoTask[context->task]->begin(),
                    context->undoTask[context->task]->end(),
                    Delete<UndoElement> ());
            context->undoTask[context->task]->clear();

            // Check whether there is type matching
            TaskHeader * father =
                (TaskHeader *) tasknetwork->getModificableTask(
                        context->taskid);
            Unifier * u = new Unifier(engine);
            if (unify2(m->getParameters(), father->getParameters(), u)) {
                m->renameVars(u, 0);
                u->applyTypeSubstitutions(context->undoTask[context->task]);
            } else {
                if (FLAG_VERBOSE) {
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: No matching types." << endl;
                    *errStream() << "Internal method parameters:" << endl;
                    for_each(m->getParameters()->begin(),
                            m->getParameters()->end(), PrintKey(errStream(), engine));
                    *errStream() << endl;
                    *errStream() << "Task parameters:" << endl;
                    for_each(father->getParameters()->begin(),
                            father->getParameters()->end(), PrintKey(errStream(), engine));
                    *errStream() << endl;
                }
                delete u;
                return false;
            }
            delete u;

            if (m->getPrecondition()) {
                context->utable =
                    m->getPrecondition()->getUnifiers(state, 0, true, 0);

                if (!context->utable || context->utable->isEmpty()) {
                    if (context->utable) {
                        delete context->utable;
                    }
                    context->utable = 0;
                    if (FLAG_VERBOSE) {
                        *errStream() << "(### " << stack.size()
                            << " ###) FAIL!!: No unifications." << endl;
                    }
                    return false;
                }
            } else {
                    context->done = true;
                    context->utable = 0;
            }
        }
    }

    vector<string> * vus = 0;
    if (FLAG_VERBOSE || FLAG_DEBUG) {

        ostringstream os;

        if (FLAG_VERBOSE) {
            if (t->isPrimitiveTask()) {
                PrimitiveTask * pt = (PrimitiveTask *) t;
                *errStream() << "(*** " << stack.size()
                    << " ***) working in action:" << endl;
                if (FLAG_VERBOSE > 1)
                    pt->print(errStream());
                else
                    pt->printHead(errStream());
                *errStream() << endl;
            } else {
                CompoundTask * ct = (CompoundTask *) t;
                *errStream() << "(*** " << stack.size() << " ***) Working in task:"
                    << endl;
                if (FLAG_VERBOSE > 1)
                    ct->print(errStream());
                else
                    ct->printHead(errStream());
                *errStream() << endl;
                Method * met = (*(context->methods))[context->mpos];
                *errStream() << "(*** " << stack.size() << " ***) Using method: "
                    << met->getName() << endl;
            }
        }

        if (context->utable) {
            if (FLAG_DEBUG)
                vus = new vector<string> ;

            if (FLAG_VERBOSE)
                *errStream() << "(*** " << stack.size() << " ***) Found: "
                    << context->utable->countUnifiers()
                    << " unification(s) (left). " << endl;

            int k = 0;
            unifierit ui, ue;
            ue = context->utable->getUnifierEnd();
            for (ui = context->utable->getUnifierBegin(); ui != ue; ui++, k++) {
                if (FLAG_VERBOSE > 1) {
                    *errStream() << "Unification [" << k << "]:" << endl;
                    (*ui)->print(errStream());
                    *errStream() << endl;
                }
                if (FLAG_DEBUG) {
                    os << "Unification: " << endl;
                    (*ui)->print(&os);
                    os << endl;
                    vus->push_back(os.str());
                }
            }
        } else if (FLAG_VERBOSE)
            *errStream() << "(*** " << stack.size() << " ***) No preconditions."
                << endl;

        if (FLAG_DEBUG) {
            *errStream() << "Selecting unification: " << endl;
            debugger->setOptions(vus);
        }

    }

    // @!@ Backtracking Point 4. Choose among the possible unifications
    if (context->utable) {
        stage = SelectUnification;
        context->unif = select->selectUnification(this);
    } else
        context->unif = -1;

    if (vus) {
        delete vus;
        vus = 0;
    }
    return true;
}

void Plan::setTimeVars(const Unifier * uf, const TPoints * tp,
        const Unifiable * t) {
    // Patch to allow the ?start and ?end queries
    ldictionarycit f;
    pkey aux;

    if (tp->first > 0) {

        pkey s = t->getTermId("?start");
        // there is a variable named ?start
        if (s.first < -1) {
            // Add the new symbol to the termtable
            // if it was not already inserted before
            std::stringstream ststr;
            ststr << "#" << tp->first;
            string st = ststr.str();
            if ((f = (domain->cdictionary).find(st.c_str()))
                    == (domain->cdictionary).end())
                // If we add the value of the start tp to the termtable.
                aux = engine->getTermTable()->addConstant(st.c_str());
            else
                aux = make_pair((*f).second, 0);

            // We check whether there is a substitution in the table
            // of unifications.
            if (!uf || !uf->getSubstitution(s.first, &aux)) {
                // apply the substitution
                ApplyVarSubstitution(0, engine)(make_pair(s.first, aux));
                if (FLAG_VERBOSE >= 2) {
                    *errStream() << "(ccc) ?start[" << s.first << "] is " << st
                        << endl;
                }
            }
        }
    }
    // the same with ?end
    if (tp->second > 0) {
        pkey e = t->getTermId("?end");
        if (e.first < -1) {
            // Add the new symbol to the termtable
            // if it was not already inserted before
            std::stringstream ststr;
            ststr << "#" << tp->second;
            string end = ststr.str();
            if ((f = (domain->cdictionary).find(end.c_str()))
                    == (domain->cdictionary).end())
                // If we add the value of the start tp to the termtable.
                aux = engine->getTermTable()->addConstant(end.c_str());
            else
                aux = make_pair((*f).second, 0);
            if (!uf || !uf->getSubstitution(e.first, &aux)) {
                // apply the substitution
                ApplyVarSubstitution(0, engine)(make_pair(e.first, aux));
                if (FLAG_VERBOSE >= 2) {
                    *errStream() << "(ccc) ?end[" << e.first << "] is " << end
                        << endl;
                }
            }
        }
    }
}

    StackNode * Plan::solve(StackNode * context) {
        if (FLAG_VERBOSE)
            *errStream() << "(*** " << stack.size() << " ***) Depth: " << stack.size()
                << endl;
        if (FLAG_VERBOSE == 3)
            *errStream() << "(*** " << stack.size() << " ***) Plan size: "
                << plan.size() << endl;
        if (FLAG_DEPTH_LIMIT > 0 && (int) stack.size() >= FLAG_DEPTH_LIMIT) {
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) FAIL!!: Maximun depth reached: "
                    << FLAG_DEPTH_LIMIT << endl;
            return 0;
        }




        while (true) {
            while (!selectUnification(context)) {
                if (!selectTask(context))
                    return 0;
            }
            try {
                // at this point I am sure I have something to do ;)
                Task * t = (*(context->offspring))[context->task];
                if (t->isPrimitiveTask()) {
                    PrimitiveTask * pt = (PrimitiveTask *) t;
                    if (context->unif != -1) {
                        Unifier * uf = context->utable->getUnifierAt(context->unif);
                        if (FLAG_VERBOSE) {
                            *errStream() << "(ccc) Performing unification: " << endl;
                            uf->print(errStream());
                            *errStream() << endl;
                        }
                        // Generate a new context
                        StackNode * next = new StackNode(engine, (&context->agenda));
                        // Copy the nodes that have been discarded, to consider them again,
                        if (!context->explored.empty())
                            next->agenda.insert(next->agenda.end(),
                                    context->explored.begin(),
                                    context->explored.end() - 1);

                        // record where I come from
                        if (!pt->isInline()) {
                            TaskHeader * th = ((TaskHeader *) tasknetwork->getTask(context->taskid));
                            pt->setParent(th->getParent());
                            pt->setParentMethod(th->getParentMethod());
                            pt->setParentHeader(th);
                            assert(t != th);
                        }

                        // insert the primitive task in the task network
                        next->oldsize = tasknetwork->getNumOfNodes();
                        tasknetwork->replacePrimitive(context->taskid, pt,
                                &(next->agenda), &(next->lAdded), &(next->lDeleted));
                        // apply the unification.
                        uf->apply(&(context->undoApply));

                        // Add the causal links generated after the unification
                        // and set who the consuming action is.
                        uf->setCLConsumer(pt);
                        CLTable * clt = uf->getModifiableCLTable();
                        context->undoCL.push_back(causalTable.addCausalLinks(pt,clt));

                        // add the primitive task to the plan
                        plan.push_back(tasknetwork->getNumOfNodes() - 1);
                        //evaluate the duration before applying the effects

                        if (domain->isTimed() && (!context->intervals
                                    || context->intervals->empty())) {
                            if (!addPTConstraints(pt, context, uf)) {
                                if (FLAG_VERBOSE)
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: (I) during temporal constraint application. "
                                        << endl;
                                if (!domain->isTimed())
                                    next->undo(tasknetwork, &plan);
                                else
                                    next->undo(tasknetwork, &plan, stp);
                                delete next;
                                throw TException;
                            }
                            TPoints tps = pt->getTPoints();
                            setTimeVars(uf, &tps, (Unifiable *) pt);
                        }

                        // aplicar efectos
                        bool eret;
                        if (domain->isTimed()) {
                            eret = pt->applyEffects(state, &(next->stateChanges),
                                    uf);
                            if (!CLThreatAnalisys(pt, next)) {
                                if (FLAG_VERBOSE)
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: (II) during temporal constraint application. "
                                        << endl;
                                next->undo(tasknetwork, &plan, stp);
                                delete next;
                                throw TException;
                            }
                        }
                        else {
                            eret = pt->applyEffects(state, &(next->stateChanges), 0);
                        }
                        if (!eret) {
                            if (FLAG_VERBOSE) {
                                *errStream() << "(### " << stack.size()
                                    << " ###) FAIL!!: (III) during effects aplication. "
                                    << endl;
                            }
                            // undo
                            if (!domain->isTimed())
                                next->undo(tasknetwork, &plan);
                            else
                                next->undo(tasknetwork, &plan, stp);
                            delete next;
                            throw TException;
                        } else {
                            if (FLAG_VERBOSE) {
                                for_each(next->stateChanges.begin(),
                                        next->stateChanges.end(),
                                        PrintUndoElementln(errStream()));
                                if (FLAG_VERBOSE == 3) {
                                    *errStream() << "(ccc) Creating new agenda:"
                                        << endl;
                                    for (VAgenda::iterator n = next->agenda.begin(); n
                                            != next->agenda.end(); n++)
                                        *errStream() << " [" << (*n).first << ","
                                            << (*n).second << "]" << endl;
                                    *errStream() << endl;
                                }
                            }
                            nodeCounter++;
                            // record the size of the termtable
                            next->ttsize = (int) engine->getTermTable()->variables.size();
                            // record which unifier it used
                            pt->setUnifier(uf);
                            return next;
                        }
                    } else {
                        // Generate a new context
                        StackNode * next = new StackNode(engine, &(context->agenda));
                        // Copy the nodes that have been discarded, to consider them again,
                        if (!context->explored.empty())
                            next->agenda.insert(next->agenda.end(),
                                    context->explored.begin(),
                                    context->explored.end() - 1);

                        // record where I come from
                        if (!pt->isInline()) {
                            TaskHeader * th = ((TaskHeader *) tasknetwork->getTask(
                                        context->taskid));
                            pt->setParent(th->getParent());
                            pt->setParentMethod(th->getParentMethod());
                            pt->setParentHeader(th);
                            assert(t != th);
                        }

                        // insert the primitive task in the task network
                        next->oldsize = tasknetwork->getNumOfNodes();
                        tasknetwork->replacePrimitive(context->taskid, pt,
                                &(next->agenda), &(next->lAdded), &(next->lDeleted));
                        // Add the causal links generated after the unification
                        context->undoCL.push_back(causalTable.addCausalLinks(pt,0));
                        // add the primitive task to the plan
                        plan.push_back(tasknetwork->getNumOfNodes() - 1);
                        //evaluate the duration before applying the effects

                        if (domain->isTimed() && (!context->intervals
                                    || context->intervals->empty())) {
                            if (!addPTConstraints(pt, context, 0)) {
                                if (FLAG_VERBOSE)
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: (IV) during temporal constraint application. "
                                        << endl;
                                if (!domain->isTimed())
                                    next->undo(tasknetwork, &plan);
                                else
                                    next->undo(tasknetwork, &plan, stp);
                                delete next;
                                throw TException;
                            }
                            TPoints tps = pt->getTPoints();
                            setTimeVars(0, &tps, (Unifiable *) pt);
                        }

                        // apply effects
                        if (!pt->getPrecondition()) {
                            bool eret;
                            if (domain->isTimed()) {
                                eret = pt->applyEffects(state, &(next->stateChanges), 0);
                                if (!CLThreatAnalisys(pt, next)) {
                                    if (FLAG_VERBOSE)
                                        *errStream() << "(### " << stack.size()
                                            << " ###) FAIL!!: (V) during temporal constraint application. "
                                            << endl;
                                    next->undo(tasknetwork, &plan, stp);
                                    delete next;
                                    throw TException;
                                }
                            }
                            else {
                                eret = pt->applyEffects(state, &(next->stateChanges), 0);
                            }
                            if (!eret) {
                                if (FLAG_VERBOSE) {
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: during effects aplication. "
                                        << endl;
                                }
                                // undo
                                if (!domain->isTimed())
                                    next->undo(tasknetwork, &plan);
                                else
                                    next->undo(tasknetwork, &plan, stp);
                                delete next;
                                throw TException;
                            }
                            else {
                                if (FLAG_VERBOSE) {
                                    for_each(next->stateChanges.begin(),
                                            next->stateChanges.end(),
                                            PrintUndoElementln(errStream()));
                                    if (FLAG_VERBOSE == 3) {
                                        *errStream() << "(ccc) Creating new agenda:"
                                            << endl;
                                        for (VAgenda::iterator n =
                                                next->agenda.begin(); n
                                                != next->agenda.end(); n++)
                                            *errStream() << " [" << (*n).first << ","
                                                << (*n).second << "]" << endl;
                                        *errStream() << endl;
                                    }
                                }
                                nodeCounter++;
                                // record the size of the termtable
                                next->ttsize
                                    = (int) engine->getTermTable()->variables.size();
                                return next;
                            }
                        }
                    }
                }
                else {
                    Method * met = (*(context->methods))[context->mpos];

                    if (context->unif != -1) {
                        Unifier * uf = context->utable->getUnifierAt(context->unif);
                        if (FLAG_VERBOSE) {
                            *errStream() << "(ccc) Performing unification: " << endl;
                            uf->print(errStream());
                            *errStream() << endl;
                        }

                        // Generate a new context
                        StackNode * next = new StackNode(engine, &(context->agenda));
                        // Copy the nodes that have been discarded, to consider them again,
                        if (!context->explored.empty())
                            next->agenda.insert(next->agenda.end(),
                                    context->explored.begin(),
                                    context->explored.end() - 1);

                        // We replace the (abstract) task by the task network corresponding
                        // to the method.
                        // I update the agenda with the newly added tasks
                        next->oldsize = tasknetwork->getNumOfNodes();
                        tasknetwork->replaceTN(context->taskid,
                                met->getTaskNetwork(), &(next->agenda),
                                &(next->lAdded), &(next->lDeleted));
                        // we apply the unification
                        uf->apply(&(context->undoApply));

                        // Add the causal links generated after the unification
                        // and set who the consuming action is.

                        nodeCounter++;
                        eCounter++;
                        // if the compound task has a cut, we discard the rest
                        // of methods left to apply
                        if (((CompoundTask *) t)->isFirst()) {
                            context->methods->clear();
                            context->methods->push_back(met);
                            context->mpos = 0;
                        }
                        // record where I come from
                        TaskHeader * th = ((TaskHeader *) tasknetwork->getTask(
                                    context->taskid));
                        if (!th->hasExpansionState())
                            th->setExpansionState(stateFingerprint(state));
                        t->setExpansionState(th->getExpansionState());
                        t->setParent(th->getParent());
                        t->setParentMethod(th->getParentMethod());
                        t->setParentHeader(th);
                        assert(t != th);

                        // for each of my children, I say that I am the parent.
                        for_each(met->getTaskNetwork()->getBeginTask(),
                                met->getTaskNetwork()->getEndTask(), MarkParent(t,
                                    met));
                        if (FLAG_VERBOSE == 3) {
                            *errStream() << "(ccc) Creating new agenda:" << endl;
                            for (VAgenda::iterator n = next->agenda.begin(); n
                                    != next->agenda.end(); n++)
                                *errStream() << " [" << (*n).first << ","
                                    << (*n).second << "]" << endl;
                            *errStream() << endl;
                        }
                        // record the size of the termtable
                        next->ttsize = (int) engine->getTermTable()->variables.size();
                        if (domain->isTimed()) {
                            if (!addCTConstraints((CompoundTask *) t, met, context)) {
                                if (FLAG_VERBOSE) {
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: (VI) during temporal constraint application. "
                                        << endl;
                                }
                                if (!domain->isTimed()) {
                                    next->undo(tasknetwork, &plan);
                                }
                                else {
                                    next->undo(tasknetwork, &plan, stp);
                                }
                                delete next;
                                throw TException;
                            }
                            TPoints tps = ((CompoundTask *) t)->getTPoints();
                            setTimeVars(uf, &tps, (Unifiable *) met);
                        }
                        // record which unifier it used
                        t->setUnifier(uf);
                        return next;
                    } else {
                        // Generate a new context
                        StackNode * next = new StackNode(engine, &(context->agenda));
                        // Copy the nodes that have been discarded, to consider them again,
                        if (!context->explored.empty())
                            next->agenda.insert(next->agenda.end(),
                                    context->explored.begin(),
                                    context->explored.end() - 1);

                        next->oldsize = tasknetwork->getNumOfNodes();
                        tasknetwork->replaceTN(context->taskid,
                                met->getTaskNetwork(), &(next->agenda),
                                &(next->lAdded), &(next->lDeleted));

                        nodeCounter++;
                        eCounter++;
                        // if the compound task has a cut, we discard the rest
                        // of methods left to apply
                        if (((CompoundTask *) t)->isFirst()) {
                            context->methods->clear();
                            context->methods->push_back(met);
                            context->mpos = 0;
                        }
                        // record where I come from
                        TaskHeader * th = ((TaskHeader *) tasknetwork->getTask(
                                    context->taskid));
                        t->setParent(th->getParent());
                        t->setParentMethod(th->getParentMethod());
                        t->setParentHeader(th);
                        assert(t != th);

                        // for each of my children, I say that I am the parent.
                        for_each(met->getTaskNetwork()->getBeginTask(),
                                met->getTaskNetwork()->getEndTask(), MarkParent(t,
                                    met));
                        if (FLAG_VERBOSE == 3) {
                            *errStream() << "(ccc) Creating new agenda:" << endl;
                            for (VAgenda::iterator n = next->agenda.begin(); n
                                    != next->agenda.end(); n++)
                                *errStream() << " [" << (*n).first << ","
                                    << (*n).second << "]" << endl;
                            *errStream() << endl;
                        }
                        // record the size of the termtable
                        next->ttsize
                            = (int) engine->getTermTable()->variables.size();
                        if (domain->isTimed()) {
                            if (!addCTConstraints((CompoundTask *) t, met, context)) {
                                if (FLAG_VERBOSE)
                                    *errStream() << "(### " << stack.size()
                                        << " ###) FAIL!!: (VII) during temporal constraint application. "
                                        << endl;
                                if (!domain->isTimed())
                                    next->undo(tasknetwork, &plan);
                                else
                                    next->undo(tasknetwork, &plan, stp);
                                delete next;
                                throw TException;
                            }
                            TPoints tps = ((CompoundTask *) t)->getTPoints();
                            setTimeVars(0, &tps, (Unifiable *) met);
                        }
                        return next;
                    }
                }
            } catch (Temporal_Exception& e) {
            };
        } // of the while loop
        return 0;
    }

bool Plan::addInmediateTConstraints(int miindex, TPoints & metp) {
    // in the task network the index in the task vector does not
    // correspond to the one of predecessors and successors
    // that is why I add one
    intvit b = tasknetwork->getPredBegin(miindex +1);
    intvit e = tasknetwork->getPredEnd(miindex +1);
    const Task * ref;
    TPoints otps;
    while (b != e) {
        // at this point all my predecessors must
        // be primitive tasks, the abstract tasks have already
        // been expanded ?? the inmediate forces them

        // to correct the asymmetry between the task vectors
        // and the pred and succ ones I subtract one from the index
        if(*b > 0){
            ref = (const Task *) tasknetwork->getTask(*b -1);
            if (ref->isPrimitiveTask()) {
                PrimitiveTask * pt = (PrimitiveTask *) ref;

                if (pt->isInline()){
                    // if it is an inline the links have to be made with the predecessors of
                    // the inline, since the inline does not generate TPs
                    addInmediateTConstraints(*b -1, metp);
                }
                else {
                    otps = ((PrimitiveTask *) ref)->getTPoints();
                    if (!stp->AddTConstraint2(otps.second, metp.first, 0, 0)) {
                        if (FLAG_VERBOSE)
                            *errStream() << "(### " << stack.size() << " ###) Error: Making inmediate temporal constraints." << endl;
                        return false;
                    }
                }
            }
            else
                assert(false);
        }
        else {
            // the links are generated with the start of the plan
            if (!stp->AddTConstraint2(0, metp.first, 0, 0)) {
                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size() << " ###) Error: Making inmediate temporal constraints." << endl;
                return false;
            }
        }
        b++;
    }
    return true;
};

bool Plan::addPTConstraints(PrimitiveTask * pt, StackNode * context,
        const Unifier * uf) {
    if (!pt->getInline()) {
        context->tcnStackSize = stp->getUndoLevels();
        stp->SetLevel();
        if (FLAG_VERBOSE) {
            *errStream() << "(*** " << stack.size()
                << " ***) Saving Simple Temporal Network: "
                << stp->getUndoLevels() << endl;
        }
        if (!generateTPoints(pt))
            return false;
        TPoints metp = pt->getTPoints();
        // add the duration constraint
        if (pt->isDurative()) {
            // we evaluate the duration expressions
            EvaluatedTCs * dexp = 0;
            EvaluatedTCs::iterator i, e;
            dexp = pt->evalDurationExp(state, uf);
            if (!dexp) {
                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) Error evaluating duration expressions."
                        << endl;
                return false;
            }
            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size() << " ***) Duration:";
                for_each(dexp->begin(), dexp->end(), PrintCTE(errStream(), 1));
                *errStream() << endl;
            }
            if (!applyDConstraints(dexp, metp)) {
                delete dexp;
                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) Error applying duration temporal constraints."
                        << endl;
                return false;
            }
            delete dexp;
        }

        // make my ts and my te relative to the tc I come from
        // if necessary
        CompoundTask * t = pt->getParent();
        Method * m = pt->getParentMethod();
        if (t) {
            TPoints ptpoint = t->getTPoints();
            // If my parent generated time points, I make myself depend on them.
            if (ptpoint.first > 0) {
                //causal links with the task that expanded me
                if (!stp->AddTConstraint2(ptpoint.first, metp.first, 0, POS_INF)) {
                    if (FLAG_VERBOSE)
                        *errStream() << "(### " << stack.size()
                            << " ###) Error: Restrincting my duration to my parent duration."
                            << endl;
                    return false;
                }
                if (!stp->AddTConstraint2(metp.second, ptpoint.second, 0,
                            POS_INF)) {
                    if (FLAG_VERBOSE)
                        *errStream() << "(### " << stack.size()
                            << " ###) Error: Restrincting my duration to my parent duration."
                            << endl;
                    return false;
                }
            }
        }

        // Get the tasks that precede me and
        // that succeed me
        // make order links with them, when
        // possible.
        if (!makeOrderLinks(context->taskid, metp)) {
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) Error: Stablishing causal link time constraints"
                    << endl;
            return false;
        }

        // Constraint analysis

        // if I am an inmediate task
        // my start is joined to the ends of my predecessor tasks
        // I access the global task network, not the local task network
        // of my method.
        // my parent context->taskid from which I expand is the one
        // that has the inmediate mark, if any
        if (tasknetwork->isInmediate(context->taskid)) {
            int miindex = tasknetwork->getIndexOf(pt);
            if (!addInmediateTConstraints(miindex,metp)) {
                return false;
            }
        }

        const vector<TCTR> * v = 0;
        if (m) {
            int index = m->getTaskNetwork()->getIndexOf(pt->getParentHeader());
            v = m->getTaskNetwork()->getTConstraints(index);
        } else
            v = tasknetwork->getTConstraints(context->taskid);

        if (!applyNetConstraints(v, metp)) {
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) Error: Appliying user defined temporal constraints"
                    << endl;
            return false;
        }

        if (!causalLinkAnalisys(pt, context)) {
            if (FLAG_VERBOSE)
                *errStream() << "(### " << stack.size()
                    << " ###) Error: In causal link analysis" << endl;
            return false;;
        }
    }

    return true;
}
;

bool Plan::causalLinkAnalisys(PrimitiveTask * pt, StackNode * context) {

    // get the time-points corresponding to the task.

    TPoints metp = pt->getTPoints();

    // We get the causal links that are consumed by this
    // task from the v.c. table. We walk them and add
    // the pertinent constraints.
    const CLTable * clt = causalTable.getConsumedLinks(pt);
    cltcite bc, ec;
    if (clt) {
        ec = clt->end();
        //We walk the causal links that are not part of the timeline
        for (bc = clt->begin(); bc != ec; bc++) {
            if (((*bc)->isNormalLink()) || (*bc)->isFluentLink()) {
                // The task that produced the link
                const PrimitiveTask * pt2 = (*bc)->getProducer();
                // The time instant at which the effect is achieved
                int res = (int) rint((*bc)->getTime());

                if (pt2) {


                    if (res < 0)
                        // by default the effects are achieved Atend
                        res = ATEND;
                    if (res >= ATEND) {
                        if (!stp->AddTConstraint2(pt2->getTPoints().second,
                                    metp.first, 0, POS_INF)) {
                            return false;
                        }
                    } else {
                        if (!stp->AddTConstraint2(pt2->getTPoints().first,
                                    metp.first, res, POS_INF)) {
                            return false;
                        }
                    }
                } else {
                    // We anchor against the initial state


                    if (res < 0 || res == ATEND)
                        res = 0;
                    if (!stp->AddTConstraint2(0, metp.first, res, POS_INF)) {
                        return false;
                    }
                }
            }
        }

        if (!stp->Closure()) {
            return false;
        }

        // The ts of the action is already fixed
        // we now walk the causal links that are part of the timeline
        // we play with them to find a new ts of the action in which
        // all the timeline ones are simultaneously true.
        context->intervals = new VIntervals();
        int max, min;
        if (problem->MAX_THORIZON)
            max = problem->MAX_THORIZON;
        else
            // this is not a good bound, make it depend on the execution time of the action
            max = abs(stp->Query(metp.second, 0)) + problem->REL_THORIZON;

        min = abs(stp->Query(metp.first, 0));

        for (bc = clt->begin(); bc != ec; bc++) {
            if ((*bc)->isTimeLineLink()) {
                ((TimeLineLiteralEffect *) (*bc)->getModificableLiteral())->merge(
                *(context->intervals), min, max);
                if (context->intervals->empty()) {
                    return false;
                }
            }
        }

        // save the size of the task network before adding the constraints
        // caused by the timeline
        if (!context->intervals->empty()) {
            if ((context->tcnpos = searchTimeLine(context,
                            *(context->intervals), 0)) == -1) {
                if (FLAG_VERBOSE)
                    *errStream() << "(### " << stack.size()
                        << " ###) FAIL!!: No more slots in time-line."
                        << endl;
                delete context->intervals;
                context->intervals = 0;
                return false;
            }
            if (FLAG_VERBOSE)
                *errStream() << "(*** " << stack.size()
                    << " ***) New time-line slot: " << context->tcnpos
                    << " from " << context->intervals->size() << "."
                    << endl;
        }
    }

    return true;
}

bool Plan::CLThreatAnalisys(PrimitiveTask * pt, StackNode * context) {
    // We now check whether the action deletes literals from the state.
    // If it does, it is necessary to add constraints so
    // that the action is not executed before other actions in the plan that need
    // that literal. This prevents the parallelization process from placing this action
    // before the others in time.
    undoit i, e = context->stateChanges.end();
    const Literal * l;
    const LiteralEffect * le;
    // Causal links table
    const CLTable * t;
    cltcite j, te;
    int res;
    TPoints ta, tb;

    ta = pt->getTPoints();

    for (i = context->stateChanges.begin(); i != e; i++) {
        if ((*i)->isUndoARLiteralState()) {
            if (!((UndoARLiteralState *) *i)->wasAdded()) {
                l = ((UndoARLiteralState *) *i)->getLiteral();
                // Search in the v.c. table for the tasks that are consumers of
                // that literal.
                t = causalTable.getLinks((LiteralEffect *) l);
                if (t) {
                    te = t->end();
                    for (j = t->begin(); j != te; j++) {
                        le = (*j)->getLiteral();
                        if (le->getPol()) {
                            if (unify(engine, l->getParameters(), le->getParameters())) {
                                tb
                                    = ((PrimitiveTask *) (*j)->getConsumer())->getTPoints();
                                if (!((PrimitiveTask *) (*j)->getConsumer())->isInline()) {
                                    res = (int) rint(
                                            ((UndoARLiteralState *) *i)->time);
                                    // check whether the effect is atstart or atend
                                    if (res < 0 || res >= ATEND) {
                                        // The effect is ATEND
                                        // Now check whether the precondition of the
                                        // task consuming the link is an
                                        // overall
                                        if ((*j)->getProtectionFirst()
                                                == (*j)->getProtectionSecond()) {
                                            // It is an ATSTART
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Deleting a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is used by the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.first, ta.second, 0,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        } else {
                                            // It is an overall or something similar
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Deleting a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is used by the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.second, ta.second, 0,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        }
                                    } else {
                                        // The effect is res units after
                                        // the START
                                        // Now check whether the precondition of the
                                        // task consuming the link is an
                                        // overall
                                        if ((*j)->getProtectionFirst()
                                                == (*j)->getProtectionSecond()) {
                                            // It is an ATSTART
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Deleting a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is used by the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.first, ta.first, res,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        } else {
                                            // It is an overall or something similar
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Deleting a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is used by the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.second, ta.first, res,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            } else {
                // The effect is added to the state. We have to check whether there is
                // some precondition that has the literal negated and
                // add the corresponding order constraints.
                l = ((UndoARLiteralState *) *i)->getLiteral();
                // Search in the v.c. table for the tasks that are consumers of
                // that literal.
                t = causalTable.getLinks((LiteralEffect *) l);
                if (t) {
                    te = t->end();
                    for (j = t->begin(); j != te; j++) {
                        le = (*j)->getLiteral();
                        if (!le->getPol()) {
                            if (unify(engine, l->getParameters(), le->getParameters())) {
                                tb
                                    = ((PrimitiveTask *) (*j)->getConsumer())->getTPoints();
                                if (!((PrimitiveTask *) (*j)->getConsumer())->isInline()) {
                                    res = (int) rint(
                                            ((UndoARLiteralState *) *i)->time);
                                    // check whether the effect is atstart or atend
                                    if (res < 0 || res >= ATEND) {
                                        // The effect is ATEND
                                        // Now check whether the precondition of the
                                        // task consuming the link is an
                                        // overall
                                        if ((*j)->getProtectionFirst()
                                                == (*j)->getProtectionSecond()) {
                                            // It is an ATSTART
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Adding a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is deleted in the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.first, ta.second, 0,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        } else {
                                            // It is an overall or something similar
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Adding a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is deleted in the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.second, ta.second, 0,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        }
                                    } else {
                                        // The effect is res units after
                                        // the START
                                        // Now check whether the precondition of the
                                        // task consuming the link is an
                                        // overall
                                        if ((*j)->getProtectionFirst()
                                                == (*j)->getProtectionSecond()) {
                                            // It is an ATSTART
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Adding a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is deleted in the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.first, ta.first, res,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        } else {
                                            // It is an overall or something similar
                                            if (pt->isInline()) {
                                                *errStream()
                                                    << "Fatal error: Adding a literal:"
                                                    << endl;
                                                le->printL(errStream());
                                                *errStream()
                                                    << "inside a :inline action that is deleted in the action:"
                                                    << endl;
                                                ((PrimitiveTask *) (*j)->getConsumer())->printHead(
                                                errStream());
                                                *errStream()
                                                    << "This causes a theat in the causal link structure that can not be solved.";
                                                *errStream()
                                                    << " :inline actions should be used for control flow only."
                                                    << endl;
                                                exit(EXIT_FAILURE);
                                            } else if (!stp->AddTConstraint2(
                                                        tb.second, ta.first, res,
                                                        POS_INF)) {
                                                return false;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool Plan::generateTPoints(Task * t) {
    unsigned int s = stp->Size();

    TPoints p;
    bool generados = false;

    if (t->isPrimitiveTask()) {
        // get the old timepoints and check
        // that they have indeed not been generated already
        p = ((PrimitiveTask *) t)->getTPoints();
        if (p.first == 0 || p.first >= s) {
            ((PrimitiveTask *) t)->setTPoints(s, s + 1);
            p = ((PrimitiveTask *) t)->getTPoints();
            generados = true;
        }
    } else if (t->isCompoundTask()) {
        p = ((CompoundTask *) t)->getTPoints();
        if (p.first == 0 || p.first >= s) {
            ((CompoundTask *) t)->setTPoints(s, s + 1);
            p = ((CompoundTask *) t)->getTPoints();
            generados = true;
        }
    } else {
        *errStream()
            << "Plan::getnerateTPoints Unable to assign timepoints to this type of task!"
            << endl;
        exit(-1);
    }
    if (generados) {
        s += 2;
        stp->InsertTPoint();
        stp->InsertTPoint();

        if (!stp->AddTConstraint2(p.first, p.second, 0, POS_INF)) {
            return false;
        }

        // make it depend on the start and end points of the plan
        if (!stp->AddTConstraint2(0, p.first, 0, POS_INF)) {
            return false;
        }

        if (!stp->AddTConstraint2(p.second, 1, 0, POS_INF)) {
            return false;
        }
    }
    return true;
}
;

bool Plan::applyNetConstraints(const vector<TCTR> * v, TPoints metp) {
    // set the constraints imposed on the duration of the target tasks.
    //
    vector<TCTR>::const_iterator i, e;
    pkey res;
    if (v) {
        e = v->end();
        for (i = v->begin(); i != e; i++) {
            pkey tpref(-1, 0);
            bool b = true;

            res = (*i).second->evaltp(state, 0, &tpref, &b);
            switch ((*i).first) {
                //////////////////////////////////////////////////////////////////////////////////////
                //Operations with DURATION
                //////////////////////////////////////////////////////////////////////////////////////
                case EQ_DUR:
                    // (= ?duration res)
                    if (tpref.first != -1) {
                        *errStream() << "Unable to evaluate time point expression."
                            << endl;
                        PrintCT pct(errStream(), 0);
                        pct(*i);
                        *errStream() << endl;
                        return false;
                    } else if (!stp->AddTConstraint2(metp.first, metp.second,
                                (int) res.second, (int) res.second))
                        return false;
                    break;
                case LEQ_DUR:
                    // (<= ?duration res)
                    if (tpref.first != -1) {
                        *errStream() << "Unable to evaluate time point expression."
                            << endl;
                        PrintCT pct(errStream(), 0);
                        pct(*i);
                        *errStream() << endl;
                        return false;
                    } else if (!stp->AddTConstraint2(metp.first, metp.second, 0,
                                (int) res.second))
                        return false;
                    break;
                case LESS_DUR:
                    // (< ?duration res)
                    if (tpref.first != -1) {
                        *errStream() << "Unable to evaluate time point expression."
                            << endl;
                        PrintCT pct(errStream(), 0);
                        pct(*i);
                        *errStream() << endl;
                        return false;
                    } else if (!stp->AddTConstraint2(metp.first, metp.second, 0,
                                (int) res.second - 1))
                        return false;
                    break;
                case GEQ_DUR:
                    // (>= ?duration res)
                    if (tpref.first != -1) {
                        *errStream() << "Unable to evaluate time point expression."
                            << endl;
                        PrintCT pct(errStream(), 0);
                        pct(*i);
                        *errStream() << endl;
                        return false;
                    } else if (!stp->AddTConstraint2(metp.first, metp.second,
                                (int) res.second, POS_INF))
                        return false;
                    break;
                case GRE_DUR:
                    // (> ?duration res)
                    if (tpref.first != -1) {
                        *errStream() << "Unable to evaluate time point expression."
                            << endl;
                        PrintCT pct(errStream(), 0);
                        pct(*i);
                        *errStream() << endl;
                        return false;
                    } else if (!stp->AddTConstraint2(metp.first, metp.second,
                                (int) res.second + 1, POS_INF))
                        return false;
                    break;
                    //////////////////////////////////////////////////////////////////////////////////////
                    //Operations with START
                    //////////////////////////////////////////////////////////////////////////////////////
                case EQ_START:
                    // (?start = ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(restp, metp.first,
                                    (int) res.second, (int) res.second))
                            return false;
                    }
                    // (= ?start res)
                    else if (!stp->AddTConstraint2(0, metp.first, (int) res.second,
                                (int) res.second))
                        return false;
                    break;
                case LEQ_START:
                    // (?start <= ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(metp.first, restp,
                                    (int) res.second, POS_INF))
                            return false;
                    }
                    // (<= ?start res)
                    else if (!stp->AddTConstraint2(0, metp.first, 0,
                                (int) res.second))
                        return false;
                    break;
                case LESS_START:
                    // (?start < ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(metp.first, restp,
                                    (int) res.second, POS_INF))
                            return false;
                    }
                    // (?start < res)
                    else if (!stp->AddTConstraint2(0, metp.first, 0,
                                (int) res.second - 1))
                        return false;
                    break;
                case GEQ_START:
                    // (?start >= ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(restp, metp.first,
                                    (int) res.second, POS_INF))
                            return false;
                    }
                    // (>= ?start res)
                    else if (!stp->AddTConstraint2(0, metp.first, (int) res.second,
                                POS_INF))
                        return false;
                    break;
                case GRE_START:
                    // (?start > ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(restp, metp.first,
                                    (int) res.second + 1, POS_INF))
                            return false;
                    }
                    // (> ?start res)
                    else if (!stp->AddTConstraint2(0, metp.first, (int) res.second
                                + 1, POS_INF))
                        return false;
                    break;
                    //////////////////////////////////////////////////////////////////////////////////////
                    //Operations with END
                    //////////////////////////////////////////////////////////////////////////////////////
                case EQ_END:
                    // (?end = ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(metp.second, restp,
                                    (int) res.second, (int) res.second))
                            return false;
                    }
                    // (= ?end res)
                    else if (!stp->AddTConstraint2(0, metp.second,
                                (int) res.second, (int) res.second))
                        return false;
                    break;
                case LEQ_END:
                    // (?end <= ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(metp.second, restp,
                                    (int) res.second, POS_INF))
                            return false;
                    }
                    // (<= ?end res)
                    else if (!stp->AddTConstraint2(0, metp.second, 0,
                                (int) res.second))
                        return false;
                    break;
                case LESS_END:
                    // (?end < ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(metp.second, restp,
                                    (int) res.second - 1, POS_INF))
                            return false;
                    }
                    // (< ?end res)
                    else if (!stp->AddTConstraint2(0, metp.second, 0,
                                (int) res.second - 1))
                        return false;
                    break;
                case GEQ_END:
                    // (?end >= ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(restp, metp.second,
                                    (int) res.second, POS_INF))
                            return false;
                    }
                    // (>= ?end res)
                    else if (!stp->AddTConstraint2(0, metp.second,
                                (int) res.second, POS_INF))
                        return false;
                    break;
                case GRE_END:
                    // (?end > ?tpres + res)
                    if (tpref.first != -1) {
                        int restp = extractTimePoint(engine, tpref);
                        if (restp == -1) {
                            *errStream() << "Invalid time point!!." << endl;
                            PrintCT pct(errStream(), 0);
                            pct(*i);
                            *errStream() << endl;
                            return false;
                        }
                        if (!stp->AddTConstraint2(restp, metp.second,
                                    (int) res.second + 1, POS_INF))
                            return false;
                    }
                    // (> ?end res)
                    else if (!stp->AddTConstraint2(0, metp.second, (int) res.second
                                + 1, POS_INF))
                        return false;
                    break;
            };
        }
    }
    return true;
}
;

bool Plan::applyDConstraints(const EvaluatedTCs * v, TPoints metp) {
    // set the constraints imposed on the duration of the primitive
    // tasks

    int value = 0;
    EvaluatedTCs::const_iterator i, e;
    if (v) {
        e = v->end();
        for (i = v->begin(); i != e; i++) {
            value = rint(i->second);
            switch (i->first) {
                ///////////////////////////////////////////////////////////////
                //Operations with DURATION
                ///////////////////////////////////////////////////////////////
                case EQ_DUR: // (= ?duration res)
                    if (!stp->AddTConstraint2(metp.first, metp.second, value, value))
                        return false;
                    break;
                case LEQ_DUR: // (<= ?duration res)
                    if (!stp->AddTConstraint2(metp.first, metp.second, 0, value))
                        return false;
                    break;
                case LESS_DUR: // (< ?duration res)
                    if (!stp->AddTConstraint2(metp.first, metp.second, 0, value - 1))
                        return false;
                    break;
                case GEQ_DUR:
                    if (!stp->AddTConstraint2(metp.first, metp.second, value,
                                POS_INF))
                        return false;
                    break;
                case GRE_DUR: // (> ?duration res)
                    if (!stp->AddTConstraint2(metp.first, metp.second, value + 1,
                                POS_INF))
                        return false;
                    break;
                default:
                    return false;
            }
        }
    }
    return true;
}
;

bool Plan::addCTConstraints(CompoundTask * ct, Method * met,
        StackNode * context) {
    TaskNetwork * tn;
    int miindex = context->taskid;
    // Structures to do the constraint analysis
    // Constraint analysis
    const vector<TCTR> * v = 0;

    // Initialisation, capture the data structures I depend on.
    //
    // my parent, a taskheader
    CompoundTask * t = ct->getParent();
    // the method that generated me
    Method * m = ct->getParentMethod();

    context->tcnStackSize = stp->getUndoLevels();

    if (m) {
        // it generated me during an expansion
        tn = m->getTaskNetwork();
        v = tn->getTConstraints(tn->getIndexOf(ct->getParentHeader()));
    }
    else {
        // I belong to the initial rt
        v = tasknetwork->getTConstraints(miindex);
    }

    // The vector v contains the timed - goals constraints on the compound task
    // if it is empty there are no constraints so we do not generate time-points
    if (!v->empty() || tasknetwork->isInmediate(miindex)) {
        stp->SetLevel();
        if (FLAG_VERBOSE) {
            *errStream() << "(*** " << stack.size()
                << " ***) Saving Simple Temporal Network: "
                << stp->getUndoLevels() << endl;
        }

        // Generate the time-points for the task.
        if (!generateTPoints(ct)) {
            if (FLAG_VERBOSE) {
                *errStream() << "Error generating time points" << endl;
            }
            return false;
        }
        TPoints metp = ct->getTPoints();

        // if I am an inmediate task
        // my start is joined to the ends of my predecessor tasks
        if (tasknetwork->isInmediate(miindex)) {
            if (!addInmediateTConstraints(miindex,metp)) {
                return false;
            }
        }


        if (t) {
            TPoints ptpoint = t->getTPoints();

            // If my parent generated time points, I make myself depend on them.
            if (ptpoint.first > 0) {
                //causal links with the task that expanded me
                if (!stp->AddTConstraint2(ptpoint.first, metp.first, 0, POS_INF)) {
                    if (FLAG_VERBOSE) {
                        *errStream() << "Error adding time constraints with my (father) expanding task" << endl;
                    }
                    return false;
                }
                if (!stp->AddTConstraint2(metp.second, ptpoint.second, 0,
                            POS_INF)) {
                    if (FLAG_VERBOSE) {
		        *errStream() << "(### " << stack.size() << " ###) Error: Adding time constraints with my (father) expanding task." << endl;
                    }
                    return false;
                }
            }
        }

        if (!applyNetConstraints(v, metp)) {
            if (FLAG_VERBOSE) {
                *errStream() << "(### " << stack.size() << " ###) Error: Applying user defined temporal constraints." << endl;
            }
            return false;
        }
    } else {
        if (t) {
            TPoints ptpoint = t->getTPoints();
            ct->setTPoints(ptpoint.first, ptpoint.second);
        }
    }
    return true;
}
;

bool Plan::makeOrderLinks(int tid, TPoints metp) {
    if (makePredOrderLinks(tid, metp)) {
        return makeSuccOrderLinks(tid, metp);
    } else
        return false;
}

bool Plan::makePredOrderLinks(int tid, TPoints metp) {

    // Get the tasks that precede me and
    // make order links with them.
    intvit b, ee = tasknetwork->getPredEnd(tid + 1);
    for (b = tasknetwork->getPredBegin(tid + 1); b != ee; b++) {
        if ((*b) != 0) {
            const Task * tmp = tasknetwork->getTask((*b) - 1);
            if (!tmp->isTaskHeader()) {
                // it is already expanded, check that it is not an
                // inline. If it is, join with the predecessors
                // of the inline
                if (((PrimitiveTask *) tmp)->getInline()) {
                    if (!makePredOrderLinks((*b) - 1, metp))
                        return false;
                } else {
                    if (!stp->AddTConstraint2(
                                ((PrimitiveTask *) tmp)->getTPoints().second,
                                metp.first, 0, POS_INF))
                        return false;
                }
            }
        }
    }
    return true;
}

bool Plan::makeSuccOrderLinks(int tid, TPoints metp) {
    // Now with the successors.
    intvit b, ee = tasknetwork->getSuccEnd(tid + 1);
    for (b = tasknetwork->getSuccBegin(tid + 1); b != ee; b++) {
        if ((*b) != 0) {
            const Task * tmp = tasknetwork->getTask((*b) - 1);
            if (!tmp->isTaskHeader()) {
                // it is already expanded, check that it is not an
                // inline. If it is, join with the successors
                // of the inline
                if (((PrimitiveTask *) tmp)->getInline()) {
                    if (!makeSuccOrderLinks((*b) - 1, metp))
                        return false;
                } else {
                    if (!stp->AddTConstraint2(metp.second,
                                ((PrimitiveTask *) tmp)->getTPoints().first, 0,
                                POS_INF))
                        return false;
                }
            }
        }
    }
    return true;
}
;

int Plan::searchTimeLine(StackNode * context, const VIntervals & intervals,
        int startpos) {
    VIcite ib, ie = intervals.end();
    int n;
    pair<int, int> tp, interval;
    bool correct = false;
    context->tl_tcnStackSize = stp->getUndoLevels();
    //
    // walk the causal links
    if (startpos < 0 || startpos >= (int) intervals.size()) {
        return -1;
    }
    Task * pt = (*(context->offspring))[context->task];
    if (pt->isPrimitiveTask()) {
        const CLTable * clt =
            causalTable.getConsumedLinks((PrimitiveTask *) pt);
        cltcite bc, ec;
        ec = clt->end();

        // we walk the intersections of the obtained intervals
        for (ib = (intervals.begin() + startpos); ib != ie && !correct; ib++) {
            // we advance until we find an intersection whose
            // associated temporal network is valid
            restoreTCN(context);
            stp->SetLevel();
            if (FLAG_VERBOSE) {
                *errStream() << "(*** " << stack.size()
                    << " ***) Saving Simple Temporal Network: "
                    << stp->getUndoLevels() << endl;
            }
            correct = true;
            // walk all the elements of the tl, get the start of the interval
            // and add it to the rt
            for (bc = clt->begin(); bc != ec && correct; bc++) {
                if ((*bc)->isTimeLineLink()) {
                    TimeLineLiteralEffect
                        * tl =
                        ((TimeLineLiteralEffect *) (*bc)->getModificableLiteral());
                    n = tl->getIndexInterval((*ib).first);
                    tp = tl->getTPoint(n);
                    if (tp.first == -1) {
                        tp = make_pair(stp->Size(), stp->Size() + 1);
                        tl->addTPoint(n, tp);
                        stp->InsertTPoint();
                        stp->InsertTPoint();
                        interval = tl->getInterval(n);
                        if (interval.first < 0)
                            interval.first = 0;
                        if (!stp->AddTConstraint2(0, tp.first, interval.first,
                                    interval.first)) {
                            correct = false;
                        }
                        if (correct && !stp->AddTConstraint2(0, tp.second,
                                    interval.second, interval.second)) {
                            correct = false;
                        }
                    }
                    if (correct && !stp->AddTConstraint2(tp.first,
                                ((PrimitiveTask *) pt)->getTPoints().first, 0,
                                POS_INF)) {
                        correct = false;
                    }
                    // it is an at-start
                    if ((*bc)->getProtectionFirst()
                            == (*bc)->getProtectionSecond()) {
                        if (correct && !stp->AddTConstraint2(
                                    ((PrimitiveTask *) pt)->getTPoints().first,
                                    tp.second, 0, POS_INF)) {
                            correct = false;
                        }
                    } else if (correct && !stp->AddTConstraint2(
                                ((PrimitiveTask *) pt)->getTPoints().second,
                                tp.second, 0, POS_INF)) {
                        correct = false;
                    }

                }
            }

        }
        if (correct)
            return distance(intervals.begin(), ib);
        restoreTCN(context);
    }
    return -1;
}

void Plan::restoreTCN(StackNode * context) {
    //if any error occurred restore the rt and the tl
    context->undoSTP(stp, context->tl_tcnStackSize);

    Task * pt = (*(context->offspring))[context->task];

    if (pt->isPrimitiveTask()) {
        const CLTable * clt =
            causalTable.getConsumedLinks((PrimitiveTask *) pt);
        cltcite bc, ec;
        ec = clt->end();
        for (bc = clt->begin(); bc != ec; bc++) {
            if ((*bc)->isTimeLineLink()) {
                TimeLineLiteralEffect
                    * tl =
                    ((TimeLineLiteralEffect *) (*bc)->getModificableLiteral());
                tl->eraseTPoint(stp->Size());
            }
        }
    }
}
;

// -----------------------------------------------------------------------------
template<class T, class TN>
struct SPrintPlan {
    SPrintPlan(ostream * os, const TN * tn, vector<pair<int, int> > * sched,
            vector<pair<time_t, time_t> > * schedt) {
        this->os = os;
        this->tn = tn;
        this->sched = sched;
        this->schedt = schedt;
    }
    ;

    void operator()(long t) const {
        const T * e = tn->getTask(t);
        if (e->isPrimitiveTask() && !((PrimitiveTask *) e)->getInline()) {
            if (sched) {
                pair<unsigned int, unsigned int> tpoints =
                    ((PrimitiveTask *) e)->getTPoints();
                ((PrimitiveTask *) e)->prettyPrint(os, tpoints, sched);
            } else if (schedt) {
                pair<unsigned int, unsigned int> tpoints =
                    ((PrimitiveTask *) e)->getTPoints();
                ((PrimitiveTask *) e)->prettyPrint(os, tpoints, schedt);
            } else
                ((PrimitiveTask *) e)->prettyPrintNoDur(os);
            *os << endl;
        }
    }
    ;

    ostream * os;
    const TN * tn;
    vector<pair<int, int> > * sched;
    vector<pair<time_t, time_t> > * schedt;
};

void Plan::printPlan(ostream * os) {
    if (hasPlan()) {
        if (domain->isTimed()) {
            if (!problem->FLAG_TIME_START || problem->FLAG_TIME_UNIT
                    == TU_UNDEFINED) {
                vector<pair<int, int> > v;
#ifdef __tcnm3
                stp->ResetSchedule();
#endif
                stp->Schedule(v);
                for_each(plan.begin(), plan.end(),
                        SPrintPlan<Task, TaskNetwork> (os, tasknetwork, &v, 0));
            } else {
                if (!schedule)
                    calculateSchedule();
                for_each(plan.begin(), plan.end(),
                        SPrintPlan<Task, TaskNetwork> (os, tasknetwork, 0,
                            schedule));
            }
        } else {
            for_each(plan.begin(), plan.end(), SPrintPlan<Task, TaskNetwork> (
                        os, tasknetwork, 0, 0));
        }
    }
}
;

// ----------------------------------------------------------------------------


void Plan::toxml(ostream * os, bool primitives, bool types, bool tcnm,
        bool compound, bool inlines) {
    if (hasPlan()) {
        XmlWriter * writer = new XmlWriter(os);
        toxml(writer, primitives, types, tcnm, compound, inlines);
        writer->flush();
        delete writer;
    }
}
;

void Plan::toxml(XmlWriter * writer, bool primitives, bool types, bool tcnm,
        bool compound, bool inlines) {
    if (hasPlan()) {
        char s[128];
        time_t start;
        if (domain->isTimed()) {
            // get the start of the plan
            if (!problem->FLAG_TIME_START)
                time(&start);
            else
                start = problem->FLAG_TIME_START;
            // convert to text format according to the given flag
            strftime(s, 127, XML_TFORMAT.c_str(), localtime(&start));
        }

        int p = getNumberOfActions();
        // we write the root tag plan
        writer->startTag("plan") ->addAttrib("name", problem->getName())
	    ->addAttrib("primitives", p)
	    ->addAttrib("inlines", (int) (plan.size() - p))
	    ->addAttrib("planning_time", (float) ((TEND -TSTART)*1.0))
	    ->addAttrib("nodes",nodeCounter)
	    ->addAttrib("expansions",eCounter)
	    ->addAttrib("inferences",mCounter);

        if (domain->isTimed()) {
            writer->addAttrib("start-date", s) ->addAttrib("time-format",
                    XML_TFORMAT.c_str()) ->addAttrib("time-unit",
                    TimeUnit2String(problem->FLAG_TIME_UNIT));
        }

        // We calculate the schedule if it has not been done already.
        if (!schedule)
            calculateSchedule();

        if (types)
            domain->typeHierarchyToxml(writer);

        // stp is only built for timed domains (see Plan::solve): a
        // non-temporal problem has no temporal network to dump.
        if (tcnm && stp) {
            stp->toxml(writer);
        }
        tasknetwork->toxml(writer, primitives, compound, inlines);

        // close the plan tag
        writer->endTag();
    }
}
;

// --------------------------------------------------------------------------------------------
struct GenerateTimes {
    time_t start_time;
    int mul;
    vector<pair<time_t, time_t> > * container;
    int inf;

    GenerateTimes(time_t st, TimeUnit u, vector<pair<time_t, time_t> > * con) {
        con->clear();
        start_time = st;
        mul = TU_Transform[(int) u];
        container = con;
        inf = 1000000000;
    }
    ;

    void operator()(const pair<int, int> & t) {
        if (t.first > inf && t.second > inf)
            container->push_back(make_pair(0, 0));
        else if (t.first > inf)
            container->push_back(make_pair(0, start_time + t.second * mul));
        else if (t.second > inf)
            container->push_back(make_pair(start_time + t.first * mul, 0));
        else
            container->push_back(make_pair(start_time + t.first * mul,
                        start_time + t.second * mul));
    }
    ;
};

vector<pair<time_t, time_t> > * Plan::ScaleTime(vector<pair<int, int> > & sol,
        time_t start_time, TimeUnit tu) {
    vector<pair<time_t, time_t> > * v = 0;
    v = new vector<pair<time_t, time_t> > ;
    for_each(sol.begin(), sol.end(), GenerateTimes(start_time, tu, v));
    return v;
}
;

// -----------------------------------------------------------------------------

void Plan::calculateSchedule(void) {
    time_t start;

    if (hasPlan()) {
        if (schedule) {
            delete schedule;
            schedule = 0;
        }
        if (domain->isTimed()) {
            if (!problem->FLAG_TIME_START)
                time(&start);
            else
                start = problem->FLAG_TIME_START;

            vector<pair<int, int> > s;
#ifdef __tcnm3
            stp->ResetSchedule();
#endif
            if (stp->Schedule(s))
                schedule = ScaleTime(s, start, problem->FLAG_TIME_UNIT);
        }
    }
}





int Plan::getNumberOfActions(void) const {
    int contador = 0;
    if (hasPlan()) {
        plancite i, e = plan.end();
        const PrimitiveTask * t;
        for (i = plan.begin(); i != e; i++) {
            t = (const PrimitiveTask *) tasknetwork->getTask((*i));
            if (!t->isInline())
                contador++;
        }
    }
    return contador;
}
;

    PlanStatistics Plan::getStatistics(void) const {
        PlanStatistics s;
        s.primitives = getNumberOfActions();
        s.inlines = (int) plan.size() - s.primitives;
        s.planning_ticks = (long long) (TEND - TSTART);
        s.nodes = nodeCounter;
        s.expansions = eCounter;
        s.inferences = mCounter;
        s.planning_time_seconds = ((double) (TEND - TSTART)) / (CLOCKS_PER_SEC * 1.0);
        return s;
    }

    pair<time_t, time_t> Plan::getTimeRef(int tpoint) {
        if (!schedule)
            calculateSchedule();
        if (schedule && tpoint < (int) schedule->size() && tpoint >= 0)
            return (*schedule)[tpoint];
        return make_pair(0, 0);
    }

    const StackNode * Plan::getContext(int index) const {
        if (index >= (int) stack.size() || index < 0)
            return 0;
        else
            return stack[index];
    }
;
