#ifndef UNDOARLITERALSTATE
#define UNDOARLITERALSTATE

#include "core/undo/undoElement.hh"
#include "core/lang/literal.hh"


/**
 * This class stores the changes produced when adding or deleting a literal
 * from the state.
 */

class UndoARLiteralState: public UndoElement
{
    public:
	UndoARLiteralState(Engine * e, Literal * l, bool v);

	virtual ~UndoARLiteralState(void);

	virtual void print(ostream * os) const;

	inline bool wasAdded(void) const {return added;};
	inline void setAdded(bool v = true) {added=v;};

	inline void setLiteral(Literal * l) {ref=l;};
	inline Literal * getLiteral(void) const {return ref;};

	/**
	 * Literal that was in the state before this addition replaced it (0 if
	 * the fact was not there). Undoing a re-add has to put it back: the
	 * addition of a literal that is already true does not create the fact,
	 * and removing the fact on backtrack would lose it.
	 */
	inline void setPrevious(Literal * l) {previous=l;};
	inline Literal * getPrevious(void) const {return previous;};

	virtual bool isUndoARLiteralState(void) const {return true;};
	virtual void undo(void);

	virtual UndoElement * clone(void) const;
	
	// Time instant at which we get the effect
	// with respect to the action that generated the effect.
	float time;

	virtual void toxml(XmlWriter * writer) const;

    protected:
	// flag to indicate whether the literal was added or deleted
	// from the state.
	bool added;
	// literal we are dealing with
	Literal * ref;
	// literal that was already in the state when an addition replaced it
	Literal * previous;
	// undo() already returned the state to its previous content
	bool undone;
};

#endif
