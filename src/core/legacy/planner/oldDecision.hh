#ifndef OLDDECISION_HH
#define OLDDECISION_HH   

#include "core/common/constants.hh"
#include "core/planner/stacknode.hh"

using namespace std;

typedef vector<Task *> VTask;
typedef vector<pair<int,int> > VODAgenda;

/**
 * This class keeps track of the decisions that were taken
 * beforehand and that may be useful for the replanning process.
 */
class OldDecision{
    public:
	/**
	 * @brief The information needed to keep the decisions that were
	 * made beforehand is extracted from the context that was used
	 * during the planning stage.
	 */
	OldDecision(const StackNode * st, const TaskNetwork * tn);

	/**
	 * Destructor
	 */
	~OldDecision(void);

	void print(ostream * os, int tab=0) const;

	/** agenda control first backtracking point*/
	Task * task_selected;

	/** flag telling whether the task is primitive or not */
	bool primitive;

	/** If the task is compound, the id of the method that was expanded */
	int method_id;

	/** The unifier that was selected */
	Unifier * u;
};

#endif /* OLDDECISION_HH */
