#ifndef TIMESTAMPED_HH
#define TIMESTAMPED_HH   

#include "core/common/constants.hh"
#include "core/common/evaluable.hh"

/**
 * This class will be inherited by those objects that can carry
 * some timestamp (typically a timed effect).
 */

class TimeStamped{
    public:
	/**
	 * Default constructor.
	 */
	TimeStamped(void) {
	    time = 0;
	};

	/**
	 * Copy constructor.
	 */
	TimeStamped(const TimeStamped * other) {
	    if(other->time) 
		time = other->time->cloneEvaluable();
	    else time=0;
	};

	/**
	 * The class destructor.
	 */
	virtual ~TimeStamped() {
	    if(time) 
		delete time;
	};

	/**
	 * Sets the moment at which the goal is achieved.
	 * Note that the function uses the pointer directly, it does not clone it.
	 */
	inline void setTime(Evaluable * c) {
	    time = c;
	};

	/**
	 * Gets the moment at which the goal is achieved.
	 */
	inline const Evaluable * getTime(void) const {return time;};

	inline Evaluable * getModificableTime(void) const {return time;};

	/**
	 * Evaluates the moment at which the effect becomes true relative to the
	 * task that achieves it.
	 */
	virtual float evalTime(void) const {
	    if(time)
		return time->eval(0,0).second;
	    else
		return ATEND;
	};

	virtual void setNewTime(const Evaluable * o) {
	    if(time) 
		delete time; 
	    time=0; 
	    if(o) 
		time = o->cloneEvaluable();
	};

	virtual void resetTime(void) {
	    if(time) 
		delete time; 
	    time = 0;
	};

	virtual bool isTimed(void) const {return (time != 0);};

    protected:
	/** Timestamp at which the effect is achieved */ 
	Evaluable * time;
};

#endif /* TIMESTAMPED_HH */
