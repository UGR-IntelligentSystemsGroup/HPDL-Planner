#ifndef UNIFIER_H
#define UNIFIER_H

#include "core/common/constants.hh"
#include <iostream>
#include <assert.h>
#include <list>
#include "core/undo/undoElement.hh"
#include "core/common/constants.hh"
#include "core/planner/causal.hh"

using namespace std;

class Type;

typedef pair<int,vector<Type *> *> TypeSubstitution;
typedef vector<TypeSubstitution> vTSubstitutions;
typedef vector<TypeSubstitution>::iterator typesubite;

typedef std::list<pair<int,pair<int,float> > > vSubstitutions;
typedef vSubstitutions::const_iterator subscit;
typedef vSubstitutions::iterator subsit;

struct ApplyVarSubstitution{
    VUndo * undo;
    Engine * engine;

    ApplyVarSubstitution(VUndo *u, Engine * e);
    void operator()(const pair<const int,pair<int,float> > & item);
};

class Unifier : public SessionObject
{
    public:
	/**
	 * Default constructor.
	 */
	explicit Unifier(Engine * e = 0);

	/** 
	 * Copy constructor.
	 * @param other The element of which we will make an exact copy.
	 */
	Unifier(Engine * e, const Unifier * other);

	/**
	 * The class destructor
	 */
	~Unifier(void);

	/**
	 * Creates a clone of this unifier.
	 * @return the clone
	 */ 
	Unifier * clone(void) const;

	/**
	 * Returns the substitution of a variable.
	 * @param i the index of the variable
	 * @param p a structure to store the returned value in.
	 * @return true if the substitution exists, false otherwise.
	 */
	bool getSubstitution(int i, pkey * p) const;

	/**
	 * Returns the substitution of a variable.
	 * @param v the name of the variable 
	 * @param p a structure to store the returned value in.
	 * @return true if the substitution exists, false otherwise.
	 */
	bool getSubstitution(const char * v, pkey * p) const;

	/**
	 * Adds a substitution to the substitutions table.
	 * !!Check that it does not already exist!!,
	 * otherwise it will blow up.
	 * @param i The index of the variable.
	 * @param p The pkey we substitute by.
	 */
	void addSubstitution(int i, pkey p);

	/**
	 * Adds a substitution to the substitutions table.
	 * Identical to the previous one, but overwrites if there is a
	 * previous substitution.
	 * @param i The index of the variable.
	 * @param p The pkey we substitute by.
	 */
	void addFSubstitution(int i, pkey p);

	/**
	 * Applies the type substitutions in case any
	 * needs to be performed.
	 */
	void applyTypeSubstitutions(VUndo * undoApply) const;

	/**
	 * Adds a type substitution to the type substitutions table.
	 * @param i The index of the variable.
	 * @param p The vector of types we want to assign.
	 */
	void addTSubstitution(int i, vector<Type *> * p);

	/**
	 * Adds a type substitution to the type substitutions table.
	 * @param i The index of the variable.
	 * @param p The vector of types we want to assign.
	 */
	void addTSubstitution2(int i, const vector<Type *> * p);

	/**
	 * This function adds to this the unifiers contained in u.
	 * It can alter the content of u.
	 * @param u The unifier from which we want to extract the information.
	 */
	void merge(Unifier * u);

	/** 
	 * Reserves memory for the causal links table. If the
	 * memory is already reserved then it does nothing
	 */
	inline void createCLTable(void) {if(!cltable) cltable = new CLTable;};

	/**
	 * Registers a causal link in the corresponding table.
	 * @param l The literal we want to link to.
	 */
	inline void addCL(Causal * c) {cltable->push_back(c);};

	/**
	 * Registers an action as consumer of the links generated
	 * during the unification.
	 * @param consumer the task, normally a primitive one although it
	 * could also be a compound task.
	 */
	void setCLConsumer(const Task * consumer);

	/** 
	 * Adds the elements stored in the link table of other
	 * to this.
	 * @param other unifier from which the causal
	 * links are to be extracted.
	 */
	void addCLTable(Unifier * other);

	/**
	 * Returns the causal links table, associated with this
	 * unification.
	 */
	inline const CLTable * getCLTable(void) const {return cltable;};

	/**
	 * Returns the causal links table, associated with this
	 * unification.
	 */
	inline CLTable * getModifiableCLTable(void) const {return cltable;};

	/**
	 * Returns true if there is any pending type substitution
	 * in the unifier
	 * @return a boolean
	 */
	inline bool hasTypeSubstitutions(void) {return (typeSubstitutions != 0);};

	/** 
	 * Prints the content of the unifier.
	 * @param os the stream we will write to
	 * @param indent the indentation to use
	 */
	void print(ostream * os, int indent=0) const;
	void printUnifications(ostream * os, int indent=0) const;

	/**
	 * Applies all pending substitutions.
	 * The changes are stored in the undo vector.
	 * @param undoApply structure to store the changes
	 * caused by the unification
	 * @return true on success
	 */
	bool apply(VUndo * undoApply=0);

	/**
	 * Applies the substitutions that affect the types of the variable..
	 * The changes are stored in the undo vector.
	 * @param undoApply structure to store the changes
	 * caused by the unification
	 * @return true on success
	 */
	bool applyTypeSubstitutions(VUndo * undoApply=0);

	/**
	 * Applies all pending variable-term substitutions.
	 * The changes are stored in the undo vector.
	 * @param undoApply structure to store the changes
	 * caused by the unification
	 * @return true on success
	 */
	bool applyVarSubstitutions(VUndo * undoApply=0);

	/**
	 * Returns the number of variable substitutions
	 */
	inline int size(void) const {return substitutions.size();};

	/**
	 * Deletes n elements from the beginning
	 */
	void erase(int n);

	/**
	 * Returns an iterator to the first substitution. 
	 */
	inline subsit begin(void) {return substitutions.begin();};

	/**
	 * Returns an iterator to the last substitution. 
	 */
	inline subsit end(void)  {return substitutions.end();};

	/**
	 * Checks whether the unifier is equal to another given one.
	 */
	bool equal(const Unifier * other) const;

	/** Structure to store the variable-by-term substitutions */
	vSubstitutions substitutions;
    protected:
	/** Vector to store the type substitutions, in case any are produced */
	vTSubstitutions * typeSubstitutions;
	/** Table of causal links consumed during the unification */
	CLTable * cltable;
};
#endif
