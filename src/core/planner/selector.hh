#ifndef SELECTOR_HH
#define SELECTOR_HH

#include "core/common/constants.hh"
#include "core/planner/stacknode.hh"
#include "core/planner/state.hh"
#include "core/htn/tasknetwork.hh"

using namespace std;

class Plan;

/**
 * This class implements the basic behaviour of the planner by performing
 * a depth-first search. There are 4 backtracking points, each
 * of them has an associated selection function in this class. If you want
 * to modify the default behaviour, it is necessary to inherit from this
 * class and reimplement the functions accordingly.
 */
class Selector{
    public:
	virtual ~Selector(void){};
	/**
	 * Given the list of tasks in the agenda to be expanded, selects
	 * one of them.
	 * @param plan The plan we operate on.
	 * @return The index of the list of unordered pending tasks in the agenda, which
	 * is to be explored.
	 * Returns -1 to force backtrack.
	 * Returns -2 to stop the planning process.
	 */
	virtual int selectFromAgenda(Plan * plan);

	/**
	 * Of the different tasks that can unify,
	 * selects one of them
	 * @param plan The plan we operate on.
	 * @return The index of the offspring children of the context to be expanded. 
	 * Returns -1 to force backtrack.
	 * Returns -2 to stop the planning process.
	 */
	virtual int selectTask(Plan * plan);

	/**
	 * If the task being expanded is abstract then it may have different methods that can be 
	 * executed. This function allows selecting the order in which the methods are evaluated.
	 * @param plan The plan we operate on.
	 * @return The context object of type StackNode keeps the list of methods methods that can
	 * be attempted to be applied.
	 * Returns -1 to force backtrack.
	 * Returns -2 to stop the planning process.
	 */
	virtual int selectMethod(Plan * plan);

	/**
	 * Selects one of the possible unifications found by the algorithm.
	 * @param plan The plan we operate on.
	 * @return An integer indicating the index in the list of unifications found 
	 * that is to be applied and which is in the context object sn->unif
	 * Returns -1 to force backtrack.
	 * Returns -2 to stop the planning process.
	 */
	virtual int selectUnification(Plan * plan);
};

#endif /* SELECTOR_HH */
