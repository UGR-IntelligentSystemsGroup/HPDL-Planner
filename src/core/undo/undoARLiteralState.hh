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
};

#endif
