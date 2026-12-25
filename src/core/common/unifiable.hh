#ifndef UNIFIABLE_HH
#define UNIFIABLE_HH

#include "core/undo/undoElement.hh"

using namespace std;

/** This class tries to represent a common interface for all those objects on
 * which the result of a unification can be applied.
 */
class Unifiable : public virtual SessionObject
{
    public:

	explicit Unifiable(Engine * e = 0) : SessionObject(e) {};
	virtual ~Unifiable(void) {};

	/**
	 * Performs a renaming of the variables, at the same time it applies
	 * the variable substitutions contained in u.
	 * @param u Structure to store the substitutions we are making
	 * @param undo Structure to be able to undo the changes that are being
	 * made during the renaming. It can be null.
	 */
	virtual void renameVars(Unifier * u,VUndo * undo){};

	/** Given the name of a variable or a constant, returns its associated identifier
	 * !!It does not look for terms of type number!!. If pair<-1,...> is returned it must not be interpreted
	 * as a number but as the element not having been found.
	 * @param name the name of the term to look for
	 * @return the pkey of the term
	*/
	virtual pair<int,float> getTermId(const char * name) const { return pair<int, float>(0,0.0); };

	/** returns true if the object contains the identifier passed as argument, in
	 * any of its variables or constants.
	 * @param id The identifier of the term searched for.
	 * @return true if we contain the searched term identifier.
	 */
	virtual bool hasTerm(int id) const { return false; };
};

#endif
