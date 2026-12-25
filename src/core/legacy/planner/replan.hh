#ifndef REPLAN_HH
#define REPLAN_HH   

#include "core/common/constants.hh"
#include "core/planner/selector.hh"
#include "core/legacy/planner/oldDecision.hh"
#include <list>

typedef std::list<int> gislist; 

using namespace std;

class Problem;

#define eqpair(x,y) ((x).first == (y).first && (x).second == (y).second)

/**
 * This class implements the plan repair process.
 */
class RePlan :public Selector{
    public:
	RePlan(Problem * prob) {setProblem(prob); maxDepth=0; seluni=-1;};

	~RePlan(void) {deleteOldDecisions();};

	/**
	 * Repairs the plan after a failed unification.
	 * @param depth Is the depth to repair at.
	 * @param uni Is the unification we want to force. -1 to
	 * try all the remaining ones.
	 */
	bool repairUnification(int depth, int uni);

	inline void setProblem(Problem * p) {this->p=p;};

	// this is the reimplementation of the decision-making functions
	// for the planning process.
	virtual int selectUnification(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan);

	virtual int selectFromAgenda(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan);

	virtual int selectTask(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan);

	virtual int selectMethod(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan);

    protected:
	/** The object that contains the plan to repair */
	Problem * p;

	/** Keeps a vector with the decisions that were taken earlier
	 * and that serve as a heuristic to search for a new plan */
	vector<OldDecision *> oldDecisions;
	// The decision element corresponding to the node being evaluated
	OldDecision * tope;
	// Node that is being evaluated in the planner
	StackNode * current;

	/**
	 * @brief Performs successive undos until reaching the depth in the search given as
	 * argument. Returns a vector with the contexts that have been popped from the
	 * context stack.
	 * @return Returns true if no error occurs.
	 */
	bool undoUntilDepth(int depth);

	/**
	 * Check whether the task and the th unify
	 */
	bool match(const Task * t , const Task * th);

	gislist * searchNode(StackNode * n, vector<StackNode *> * l, int from);

	/**
	 * depth from which the repair will be performed. It does not repair beyond
	 * this depth in the search.
	 */
	int maxDepth;

	/**
	 * Is the unification selection taken to perform the replanning.
	 */
	int seluni;

	/**
	 * This is the index that tracks the list of old nodes where we
	 * follow the earlier trail.
	 */
	int posOD;

	/**
	 * Clears the contents of the oldDeccisions vector
	 */
	void deleteOldDecisions(void);

	/**
	 * Compares the agendas of two nodes in the search space.
	 * Returns a number very close to one the more similar they are.
	 * @param a first node to compare, assumed to be from the plan being repaired
	 * @param b the second node, assumed to be from the old plan
	 */
	double compareAgenda(StackNode * a, StackNode * b);

	/**
	 * The order in which the select methods are called.
	 * It is used to determine whether any backtracking occurred.
	 */
	int orden;
};

#endif /* REPLAN_HH */
