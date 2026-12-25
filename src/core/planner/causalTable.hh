#ifndef CAUSALTABLE_HH
#define CAUSALTABLE_HH   

#include "core/common/constants.hh"
#include "core/planner/causal.hh"
#include <unordered_map>
#include "core/undo/undoCLinks.hh"

typedef std::unordered_map<const Task *, CLTable *> CLDictionary;
typedef CLDictionary::const_iterator cldcite;
typedef CLDictionary::iterator cldite;

typedef std::unordered_map<int, CLTable *> CLIDictionary;
typedef CLIDictionary::const_iterator cclid_ite;
typedef CLIDictionary::iterator clid_ite;

/**
 * This class manages the causal link table between plan actions
 * of the plan so that they can be accessed in an easy and
 * efficient way.
 *
 * Discussion about efficiency:
 *
 * A double hash table is used to store the causal link structures.
 * The key used to access the hash tables is the pointer
 * of the task whose links we want to query.
 * - The efficiency of insertion depends on the number of causal links
 *   consumed by a task. New entries must be created in the hash tables
 *   and the new references added.
 * - Deletion is the slowest process, since it requires making sure
 *   not to introduce inconsistencies. It depends on the number of links to delete.
 * - Access to both produced and consumed links is constant
 *   time (hash access). Walking through the links is o(n) where n is the
 *   number of links.
 */
class CausalTable{
    public:
	/**
	 * The class destructor.
	 */
	~CausalTable(void);

	/**
	 * Deletes all the links stored in the table.
	 * Frees all the memory.
	 */
	void clean(void);

	/**
	 * Adds a causal link.
	 * NOTE: This function and in general this data structure are designed
	 * specifically to fit into the process the planner follows.
	 * The CLTable passed as argument is expected to have been generated during a
	 * unification process, therefore the memory used by this structure
	 * will not be freed (nor copied); note that it is passed as a constant pointer.
	 * If the unifier frees the cltable at some moment it can leave the causal
	 * link table inconsistent. These risks are as always taken
	 * for efficiency reasons.
	 * @param consumer is the action that consumes the links. It can be a
	 * primitive task (the most usual) although it could also be a compound action.
	 * @param t is the table that stores the links generated after a unification
	 * @return A structure with the information needed to undo the changes caused
	 * on the causal structure.
	 */
	UndoCLinks * addCausalLinks(const Task * consumer, CLTable * t);

	/**
	 * Deletes the causal links consumed by the action passed
	 * as argument. This operation could generate inconsistencies in the structure
	 * in which case it will abort.
	 * @param The consuming action of the links.
	 * @return Returns true in case the task was found and deleted
	 * correctly.
	 */
	bool eraseCausalLinks(const Task * consumer);

	/**
	 * Returns a vector with the causal links that start at the
	 * action. null in case they do not exist.
	 * @param p The action
	 * @return the vector, null if it has none
	 */
	const CLTable * getProducedLinks(const PrimitiveTask * p) const;

	/**
	 * Returns a vector with the causal links consumed by the
	 * action. null in case they do not exist.
	 * @param p The action
	 * @return the vector, null if it has none
	 */
	const CLTable * getConsumedLinks(const Task * p) const;

	/**
	 * Prints the causal structure on screen
	 * @param os An output stream.
	 */
	void print(ostream * os) const;

	/**
	 * Prints the links consumed by a given task
	 * to a stream. 
	 * @param os An output stream.
	 */
	void printConsumed(ostream * os, const Task * t) const;

	/**
	 * Prints the links produced by a given task
	 * to a stream. 
	 * @param os An output stream.
	 */
	void printProduced(ostream * os, const Task * t) const;

	/**
	 * Writes the causal structure in a format interpretable
	 * by dot, which can be displayed graphically.
	 * @param os An output stream.
	 */
	void plot(ostream * os) const;

	/**
	 * Determines whether there is a causal relation between two tasks.
	 */
	bool hasCausalLinks(const Task * a, const Task * b) const;

	/**
	 * Returns the list of links that use a given literal.
	 */
	const CLTable * getLinks(const LiteralEffect * e) const;

        /**
         * Tests the consistency of the causal structure, useful
         * for debugging, it is a slow process
         **/
        void checkConsistency(void) const;

    protected:

	/** 
	 * Hash structure that stores the causal links produced 
	 * by a given task.
	 */
	CLDictionary produced;

	/** 
	 * Hash structure that stores the causal links consumed 
	 * by a given task.
	 */
	CLDictionary consumed;

	/**
	 * This structure maintains the inverse structure of the consumed
	 * links, it is accessed by the literal identifier and it gives
	 * back the list of tasks that consume that link.
	 */
	CLIDictionary invConsumed;

};

/**
 * The causal link table is declared as a global variable
 * for the whole program. By including this file there is immediate access
 * to that table
 */
extern CausalTable causalTable; 

#endif /* CAUSALTABLE_HH */
