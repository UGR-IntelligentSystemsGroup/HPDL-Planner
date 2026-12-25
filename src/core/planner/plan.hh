#ifndef PLAN_HH
#define PLAN_HH

#include "core/common/constants.hh"
#include <list>
#include <vector>
#include "core/planner/selector.hh"
#include "core/domain/problem.hh"
#include "core/domain/domain.hh"
#include "core/constraints/tcnm.hh"
#include "core/planner/stacknode.hh"
#include "core/common/clock.hh"
#include "core/planner/expansiontree.hh"
#include "output/planwriter.hh"

using namespace std;
using namespace Pocima;

class TermTable;
class SearchStrategy;
class Frontier;
class Heuristic;
struct SearchConfig;
class PlanSearchAccess;

// The stage the planner is in.
enum Stage{SelectAgenda,SelectTask,SelectMethod,SelectUnification};

/**
 * Class that implements the planning process and stores the resulting
 * plan
 */
class Plan : public SessionObject {
    public:
    // ----------------------------------------------------------------------
    // Environment variables
    // ----------------------------------------------------------------------
    /** Maximum number of expansions allowed during the plan search
    If it is exceeded it provokes the termination of the program.
    A value <= 0 is taken as infinite. */
    int FLAG_EXPANSIONS_LIMIT;
    /** Maximum depth limit that will be attempted during the plan
    If it is exceeded it forces a backtracking.
    A value <= 0 is taken as infinite. */
    int FLAG_DEPTH_LIMIT;
    /** Maximum limit for the execution time in seconds. */
    int FLAG_TLIMIT;
    /** Controls the output format of dates in XML */
    string XML_TFORMAT;
    /** Controls the debug messages the planner displays on screen */
    int FLAG_VERBOSE;

    // Prints decomposition tree
    bool FLAG_TREE;

    // ----------------------------------------------------------------------
    // Funciones
    // ----------------------------------------------------------------------

    /**
    * Plan constructor
    * @param d The domain to solve.
    * @param p Its associated problem.
    **/
    Plan(Engine * e, const Domain * d, const Problem * p);

    ~Plan(void);

    /**
    * @brief Returns a pointer to the problem domain.
    */
    inline const Domain * getDomain(void) const {return domain;};

    /**
    * @brief Returns a pointer to the problem to solve.
    */
    inline const Problem * getProblem(void) const {return problem;};

    /**
    @brief Launches the planning process to try to solve the problem.
    @param plan It is an empty vector where the plan actions will be stored.
    The returned plan is completely linear. The memory of the passed vector must
    already be reserved before making the call.
    @return true if a plan was found, false otherwise.
    */
    bool solve(void);

    /**
    * This function prints the resulting plan.
    * @param os the stream where we want to write.
    **/
    void printPlan(ostream * os);

    /**
    * Returns an XML document with the description of the resulting plan.
    * @param os the stream where we want to write.
    * @param compound Information from the abstract tasks is also obtained.
    * @param inlines Information from the inline tasks is also obtained.
    **/
    void toxml(ostream * os, bool primitives= true, bool types =false, bool tcnm=false, bool compound=false, bool inlines=false);

    void toxml(XmlWriter * writer, bool primitives = true, bool types=false, bool tcnm=false, bool compound=false, bool inlines=false);

    /**
    * Returns the task network we are working with
    */
    const TaskNetwork * getTaskNetwork(void) const {return tasknetwork;};

    /**
    * Returns the plan once we have obtained one.
    */
    const TPlan * getPlan(void) const {return &plan;};

    /**
    * Returns the temporal constraint network.
    */
    const STP * getSTP(void) const {return stp;};

    /**
    * Returns the current state.
    */
    const State * getState(void) const {return state;};

    /**
    * Beware: an unprotected pointer is returned, be careful
    * with how the state is modified.
    **/
    State * getModificableState(void) {return state;};

    /**
    * Returns the current state.
    */
    const State * getCurrentState(void) const {return state;};

    /**
    * Sets the selection algorithms.
    */
    inline void setSelector(Selector * s) {this->select = s;};

    /**
    * Injects the search strategy (SearchStrategy port, see
    * core/planner/search/searchstrategy.hh). Plan takes ownership of the
    * object and frees it in its destructor or when replacing it; passing 0 frees the
    * current one. If none is injected, solve() uses DepthFirstSearch (the
    * historical search).
    */
    void setSearchStrategy(SearchStrategy * s);
    SearchStrategy * getSearchStrategy(void) const;

    /**
    * Injects the open list (Frontier port). Ownership: as with the strategy.
    * Reserved for future strategies; the default DFS uses Plan::stack.
    */
    void setFrontier(Frontier * f);
    Frontier * getFrontier(void) const;

    /**
    * Injects the heuristic (Heuristic port). Ownership: as with the strategy.
    */
    void setHeuristic(Heuristic * h);
    Heuristic * getHeuristic(void) const;

    /**
    * Applies a SearchConfig: resolves the names with the registries of
    * ports (SearchStrategies, Frontiers, Heuristics), injects the resulting
    * objects and copies limits and flags. If some name does not exist it returns
    * false without touching the plan.
    */
    bool configureSearch(const SearchConfig & cfg);

    /**
    * Returns the initial context.
    **/
    inline const StackNode * getInitialContext(void) const {return stack.front();};

    /**
    * Returns the plan in its current state.
    **/
    inline const TPlan * getCurrentPlan(void) const {return &plan;};

    /**
    * This function is for internal use. It should not be called as it is potentially
    * dangerous.
    **/
    int deleteFromState(int id, const KeyList * params);

    /**
    * This function is for internal use. It should not be called as it is potentially
    * dangerous.
    * @return 0 on success, another number on error.
    **/
    int deleteFromState(const Literal * l);

    /**
    * This function is for internal use. It should not be called as it is potentially
    * dangerous.
    **/
    int addToState(Literal * l);

    /**
    * Returns the agenda.
    **/
    inline const StackNode * getCurrentContext(void) const {if(stack.empty()) return 0; else return stack.back();};

    /**
    * Returns the current context the planner is in.
    **/
    inline const VAgenda * getCurrentAgenda(void) const {if(stack.empty()) return 0; else return &(stack.back()->agenda);};

    /**
    * Prints the statistics about planning time and so on into the
    * stream passed as an argument.
    */
    void printStatistics(ostream * flow) const;

    /**
    * Returns the stage the planner is at.
    **/
    inline Stage getStage(void) const {return stage;};

    /**
    * Returns true if a plan was found.
    **/
    inline bool hasPlan(void) const {return hasplan;};

    /**
    * Returns the number of roots of the expansion tree.
    */
    int getNumberOfRoots(void);

    /**
    * Returns the i-th root of the expansion tree.
    */
    const Task * getRoot(int i);

    /**
    * Returns a node given a key.
    */
    const NodeTaskTree * getNode(int k);

    /**
    * Returns the number of primitive actions of the obtained plan.
    */
    int getNumberOfActions(void) const;

    /**
     * Returns the session termtable (lent by the Engine when creating the plan).
     * The output adapters use it to name the parameters.
     */
    inline TermTable * getTermTable(void) const {return termtable;};

    inline void setTermTable(TermTable * tt) {termtable = tt;};

    /**
     * Returns the statistics of the last search in the form consumed by
     * the PlanWriter port (see output/planwriter.hh).
     */
    PlanStatistics getStatistics(void) const;

    /**
    * Returns the temporal reference of the schedule for a given time-point.
    * The function will return an indeterminate value if the plan is not temporal and is not
    * finished.
    **/
    pair<time_t,time_t> getTimeRef(int tpoint);

    /**
    * Returns the plan schedule if there is one computed.
    * Call calculateSchedule for it to compute it.
    * A plan must have been obtained to call this function.
    **/
    vector<pair<time_t,time_t> > * getSchedule(void) {return schedule;};

    /**
    * Computes the scheduling for the tasks once
    * a plan has been obtained.
    * It sets in the global variable schedule the start
    * and end times found for each task.
    */
    void calculateSchedule(void);

    /**
    * Returns the index of the current planning context.
    **/
    inline int getContextIndex(void) const {return (int)stack.size();};

    /**
    * Returns the context given a position index..
    **/
    const StackNode * getContext(int index) const;

    protected:
    /**
    * The planning domain.
    */
    const Domain * domain;
    /**
    * The problem to solve.
    */
    const Problem * problem;

    /** Structure for the current state */
    State * state;

    /** Structure holding information about the current task network */
    TaskNetwork * tasknetwork;

    /** Session term table (lent; the Engine frees it). */
    TermTable * termtable;

    /** Vector where we keep the identifiers of the tasks that are being
    * added to the plan */
    TPlan plan;

    /** stack of "recursive" calls, it keeps the planner state
    along the execution in each of the nodes of the search tree. */
    vector<StackNode *> stack;
    vector<StackNode *> stack_copy; // For the decomposition tree

    /** Structure to hold the temporal constraint network */
    STP * stp;

    /** Functions for the selection of the various alternatives during
    * the exploration of the search tree */
    Selector * select;

    /** Injected search strategy; 0 = DepthFirstSearch by default. */
    SearchStrategy * searchstrategy;

    /** Injected open list (Frontier port; reserved for future strategies). */
    Frontier * frontier;

    /** Injected heuristic (Heuristic port; reserved for future strategies). */
    Heuristic * heuristic;

    /** Counter of the nodes generated during the exploration */
    int nodeCounter;

    /** Counter of expansions */
    int eCounter;

    /** Counter of inferences made */
    int mCounter;

    /** Time at which the planner execution started. */
    clock_t TSTART;

    /** Time at which the planner execution ended. */
    clock_t TEND;

    /** Other timers */
    ChronometerRealTime c1;
    ChronometerUsedTime c2;
    ChronometerSystemTime c3;

    /** Counters to collect statistics */
    int cortados;
    int CL;
    int directos;

    /**
    * The stage the planner is in.
    */
    Stage stage;

    /**
    * Result of computing the schedule
    **/
    vector<pair<time_t,time_t> > * schedule;

    /**
    * Flag indicating whether a plan was found.
    **/
    bool hasplan;

    /**
    * This structure encodes the expansion tree.
    */
    ExpansionTree * etree;

    /** Bounded access of the DFS adapter to the search internals (search/planaccess.hh). */
    friend class PlanSearchAccess;

    /**
    * Frees the memory reserved by the data structures
    */
    void reset(void);

    /**
    * Initializes the data structures before performing the planning.
    */
    void init(void);

    /**
    * main loop of the planning algorithm.
    * @param context It is the current execution context.
    * @return The next execution context.
    **/
    StackNode * solve(StackNode * context);

    /**
    * Function that selects a task from the list available
    * in the agenda.
    * @param context It is the current execution context.
    * @return true if it succeeded, false if some failure occurred
    */
    bool selectTask(StackNode * context);

    /**
    * Selects one of the possible unifications.
    * @param context It is the current execution context.
    * @return true if it succeeded, false if some failure occurred
    */
    bool selectUnification(StackNode * context);

    /** functions for handling the tl. */

    bool addPTConstraints(PrimitiveTask * pt, StackNode * context, const Unifier * uf);

    bool addCTConstraints(CompoundTask * pt, Method * met, StackNode * context);

    bool addInmediateTConstraints(int miindex, TPoints & metp);

    /**
    * Performs an analysis of the causal structure of the plan, to add constraints
    * to the temporal network, and guarantee the correct parallelism
    * among the primitive actions.
    */
    bool causalLinkAnalisys(PrimitiveTask * pt, StackNode * context);
    bool CLThreatAnalisys(PrimitiveTask * pt, StackNode * context);

    /**
    * Applies the temporal constraints defined in the task network.
    */
    bool applyNetConstraints(const vector<TCTR> * v, TPoints metp);
    /**
    * Applies the temporal constraints defined in the duration of a
    * primitive task
    */
    bool applyDConstraints(const EvaluatedTCs * v, TPoints metp);

    int searchTimeLine(StackNode * context, const VIntervals & intervals, int startpos);

    void restoreTCN(StackNode *);

    bool makeOrderLinks(int tid,TPoints metp);
    bool makeSuccOrderLinks(int tid, TPoints metp);
    bool makePredOrderLinks(int tid, TPoints metp);
    void setTimeVars(const Unifier * uf, const TPoints * tp, const Unifiable * t);

    /**
    * Generates the time-points for a given task.
    **/
    bool generateTPoints(Task * t);

    /**
    * Performs or establishes the change of time units, for a given solution
    * obtained with Schedule.
    * @param solution is a vector generated by the schedule of the stp.
    * @param start_time Moment that will be taken as instant 0.
    * @param tu Time unit to take for scaling
    */
    vector<pair<time_t,time_t> > * ScaleTime(vector<pair<int,int> > & solution, time_t start_time, TimeUnit tu=TU_HOURS);

    /**
    * Generates the structure that encodes the expansion tree.
    */
    void generateETree(void);
};


#endif

