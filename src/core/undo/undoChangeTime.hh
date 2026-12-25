#ifndef UNDOCHANGETIME_HH
#define UNDOCHANGETIME_HH

#include "core/common/constants.hh"
#include "core/undo/undoElement.hh"
#include "core/constraints/timeStamped.hh"

/** 
 * This class stores the information needed to undo the changes
 * caused on the time stamp of an object 
 * a variable or a literal.
 */
class UndoChangeTime :public UndoElement 
{
    public:
	/**
	 * Class constructor.
	 * @param o The object on which the time changes are applied.
	 * @param time It is the old time to be recovered 
	 * after doing the undo.
	 */
	UndoChangeTime(Engine * e, TimeStamped * o, Evaluable * time, const Evaluable * new_time) : SessionObject(e) {
	    obj=o; 
	    oldTime=time;
	    if(new_time)
		newTime = new_time->cloneEvaluable();
	    else
		newTime = 0;
	};

	/**
	 * Destructor.
	 */
	~UndoChangeTime() {
	    if (oldTime) delete oldTime;
	    if (newTime) delete newTime;
	}

	/**
	 * The function that performs the undo.
	 */
        virtual void undo(void){
	    // the current time value is deleted if there is one
	    obj->resetTime();
	    obj->setTime(oldTime);
	    oldTime = 0;
	};

        virtual void print(ostream * os) const {*os << "Time change to: "; if(oldTime) oldTime->printEvaluable(os); else *os << "null"; *os << endl;};

	virtual bool isUndoChangeTime(void) const {return true;};

	UndoElement* clone(void) const{return new UndoChangeTime(engine, obj,oldTime->cloneEvaluable(),newTime);};

	virtual void toxml(XmlWriter * writer) const{
	    writer->startTag("changeTime");
	    writer->startTag("from");
	    if(oldTime)
		oldTime->toxmlEvaluable(writer);
	    writer->endTag();
	    writer->startTag("to");
	    if(newTime)
		newTime->toxmlEvaluable(writer);
	    writer->endTag();
	    writer->endTag();
	};

    protected:
	/** object on which to apply the undo. */
	TimeStamped * obj;
	/** The old time */
	Evaluable * oldTime;
	/** The new time */
	Evaluable * newTime;
};

#endif
