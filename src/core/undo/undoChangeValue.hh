#ifndef UNDOCHANGEVALUE_HH
#define UNDOCHANGEVALUE_HH

#include "core/common/constants.hh"
#include "core/undo/undoElement.hh"
#include "core/common/termTable.hh"
#include "input/papi.hh"
#include "output/xmlwriter.hh"

using namespace std;
class UndoChangeValue;

struct SREQUAL
{
    UndoChangeValue * sr;
    SREQUAL(UndoChangeValue * base) {sr=base;};

    bool operator()(UndoChangeValue * o) const
    {
        return (sr == o);
    };
};

class ValueChangeable : public virtual SessionObject
{
    public:
	explicit ValueChangeable(Engine * e = 0) : SessionObject(e) {};
	virtual void setVar(int pos, pkey &newval) {};
	virtual void vcprint(ostream * os, int nindent=0) const {};
	virtual ~ValueChangeable() {};
	virtual void vctoxml(ostream * os) const{
	    XmlWriter w(os);
	    vctoxml(&w);
	    w.flush();
	};
	virtual void vctoxml(XmlWriter * writer) const {};
};

/**
 * This class stores the information needed to undo the changes
 * made on an element that can hold values, for example
 * a variable or a literal.
 */

class UndoChangeValue :public UndoElement
{
    public:
	// Position in a vector or in any other structure of the value
	// that we have changed.
        int pos;
	// old value to restore.
        pkey val;
	// the target class that suffered the changes
        ValueChangeable *target;
	// value it was changed to.
	pkey new_val;

        virtual void undo(void);

        virtual  ~UndoChangeValue(void)
        {
            target= 0;
	    time = -1;
        }

        UndoChangeValue(Engine * e, ValueChangeable *target, int pos, pkey id, pkey newval) : SessionObject(e) {
	    this->pos = pos;
	    this->val = id;
	    this->target=target;
	    this->new_val = newval;
	};

        UndoChangeValue(Engine * e, const UndoChangeValue * u) : SessionObject(e) {
	    this->pos = u->pos;
	    this->val = u->val;
	    this->target= u->target;
	    this->new_val = u->new_val;
	    this->time = u->time;
	};

        virtual bool refers(int id) const {return (val.first == id);};

	virtual bool hasTarget(const ValueChangeable *t) {return t == target;};

        inline void applySubstitution(pkey ttsb)
        {
            target->setVar(pos,ttsb);
        };

        virtual void setTarget(void * t) {target = (ValueChangeable *) t;};

        virtual ValueChangeable * getTarget(void) const {return target;};

        virtual void print(ostream * os) const;

	virtual bool isUndoChangeValue(void) const {return true;};

	virtual UndoElement * clone(void) const {
	    return new UndoChangeValue(engine, this);
	};

	virtual void toxml(XmlWriter * writer) const;

	// Time instant at which we obtained the effect
	// relative to the action that generated the effect.
	float time;
};

typedef vector<UndoChangeValue *> VReferences;
typedef VReferences::const_iterator referencescit;
typedef VReferences::iterator referencesit;
#endif
