#ifndef STACKNODE_HH
#define STACKNODE_HH

#include "core/common/constants.hh"
#include <string>
#include <vector>
#include <list>
#include "core/htn/method.hh"
#include "core/undo/undoElement.hh"
#include "core/constraints/tcnm.hh"


using namespace std;

typedef vector<pair<int,bool> > VAgenda;
typedef vector<pair<bool,pair<int,int> > > VLinks;
typedef vector<Method *> VMethods;
typedef vector<VUndo *> VVUndo;

typedef vector<int>::iterator vintit;
typedef vector<int>::const_iterator vintcit;
typedef VLinks::const_iterator vlit;
typedef vector<pair<int,int> > VIntervals;

/** Type to store the indices of the task network that represent
 * the tasks that will be part of the plan. */
typedef list<int> TPlan;
typedef TPlan::iterator planite;
typedef TPlan::const_iterator plancite;


 /**
  * Broadly speaking we can distinguish the information stored in a stack node
  * into two large groups: information holding the "current state (context)" and information
  * to be able to return to the previous context (undo information)
  */
/*!
    This class is for internal use, it stores the information needed to be able to backtrack
    during the search process. The depth-first search process is "incremental", this
    node stores the information of the increment. The information of the context in which
    the function Problem::solve is left is also stored in the class so it can recover correctly after a backtracking.\n
    Although for convenience all the members of the class are public, special
    care must be taken when altering them.\n
    Broadly speaking we can distinguish the members of the StackNode class stored in the stack
    Problem::Stack
    into two large groups: information holding the "current state (context)" and information
    to be able to return to the previous context (undo information).
 */
class StackNode : public SessionObject
{
    public:
	// -------------------------------------------------------------------
	// VARIABLE DECLARATIONS
	// -------------------------------------------------------------------

	// UNDO INFORMATION

        /*! structure to store information about the links changed in the
        task network */
        VLinks lAdded;
        VLinks lDeleted;
        int oldsize;

        /*! structure to do the "undo" of the unifications. */
        VUndo undoApply;

        /*! structure to do the "undo" in the causal link table. */
        VUndo undoCL;

	/*! undo of the variable substitutions in the tasks */
        VVUndo undoTask;

	/// Undo for the decisions taken against the timeline

	/** Vector with the intersections calculated in the timeline */
	VIntervals * intervals;

	/** Position at which we find the last valid intersection */
	int tcnpos;

	/** Top of the task network stack before applying the constraints
	 * imposed by the timeline */
	int tl_tcnStackSize;

	/** Top of the task network stack before applying
	 * any constraint*/
	int tcnStackSize;

	/*! structure to store information about the changes in the state */
	VUndo stateChanges;

	// CURRENT CONTEXT INFORMATION

        /*! Agenda of pending tasks */
        VAgenda agenda;

	/// registry of tasks already considered from the agenda
	VAgenda explored;

	// This point is reached after a backtracking
	bool backtrack;

        /*! The task I am expanding in the task network */
        int taskid;

        /*! The node is executed as immediate */
        int inmediate;

        /*! List of tasks that have unified and are still to be expanded */
        vector<Task *> * offspring;

        /*! Of that list of tasks, the task I am at */
        int task;

        /*! Of that list of unifications ... the one I am at */
        int unif;

        /*! List of unifications found for task */
        UnifierTable * utable;

        /*! List of unexpanded methods if task is a compound task */
        VMethods * methods;

        /*! Of the list of methods... the one I am at */
        int mpos;

        /*! Flag to control that we do not fall into an infinite loop when a task
           has no preconditions */
        bool done;

	/** Size of the termtable */
	int ttsize;

	// -------------------------------------------------------------------
	// FUNCTION DECLARATIONS
	// -------------------------------------------------------------------

	// Initialize the data structures.
        explicit StackNode(Engine * e = 0);

	/**
	 * Copy constructor. Be careful with it, it should not be used if you do not know
	 * what you are doing. It does not make a complete copy of the context. WARNING!, only
	 * of the decision points.
	 */
	StackNode(Engine * e, const StackNode * o);

	StackNode(Engine * e, const VAgenda * a);

	// node destructor
        ~StackNode(void);

	// --------------------------------------------------------------------
	// UNDO INFORMATION
	// --------------------------------------------------------------------

	/*! Performs the "complete" undo to return to the previous context, when
	 * there are no more options left */
	void undo(TaskNetwork * tasknetwork, TPlan * plan);

	void undo(TaskNetwork * tasknetwork, TPlan * plan, STP * stp);

	/**
	 * Restores all the decision points as if no
	 * selection had been made yet.
	 */
	void restoreAllDP(void);

	/**
	 * Undoes the changes caused on the temporal constraint network
	 * @param l If left at -1 (by default) it will restore up to the level saved
	 * in the context stack
	 */
	void undoSTP(STP * stp, int l=-1);

	// --------------------------------------------------------------------

	/// undoes the effects produced by a primitive action
	void undoEffects(void);

	void clearUndoEffects(void);
	// --------------------------------------------------------------------

	/// undo changes on the task network and the plan
	void undoTaskNetwork(TaskNetwork * tasknetwork, TPlan * plan);

	void clearUndoTaskNetwork(void);

	// --------------------------------------------------------------------
        void clearUndoApply(void);

	void undoApplyUnification(void);
	// --------------------------------------------------------------------

	// --------------------------------------------------------------------
        void clearUndoCL(void);

	void undoCLchanges(void);
	// --------------------------------------------------------------------

        void clearUndoTask(void);

	// t will normally match this->task
	void undoTaskSelection(int t);

	void undoPlan(TPlan * plan, TaskNetwork * tasknetwork);

	// --------------------------------------------------------------------
	// CURRENT CONTEXT INFORMATION
	// --------------------------------------------------------------------

	/// remove the i-th task because it has already been explored
	void removeTask(int index);

	/// make a copy of the agenda
        void copyAgenda(const VAgenda * other) {if(other) agenda.insert(agenda.end(),other->begin(),other->end());};


};
#endif
