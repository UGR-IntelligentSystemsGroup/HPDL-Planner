#ifndef TIME_INTERVAL_HH
#define TIME_INTERVAL_HH

#include <iostream>
#include <limits.h>

#define ATSTART 0
#define ATEND INT_MAX

class Unifier;
class Evaluable;
class State;

/**
 * This class defines a time interval.
 * Intervals are computed using two temporal expressions represented by
 * fluents, the start and the end.
 * For consistency start <= end is assumed, although this sometimes cannot be checked
 * until planning time.
 * If no start and end times were set, they are evaluated as 0.
 * If the start time is set but the end is not, the interval is evaluated as
 * a single point, that is, the start and end times will be the same.
 * If the end time is set but the start is not, the interval is evaluated as
 * between start = 0 and the time set in the end
 */
class TimeInterval : public SessionObject {
    public:
	/**
	 * Default constructor.
	 */
	explicit TimeInterval(Engine * e = 0);

	/**
	 * Copy constructor.
	 * /param other The object to copy.
	 */
	TimeInterval(Engine * e, const TimeInterval * other);

	/**
	 * Destructor
	 */
	virtual ~TimeInterval(void);

	/**
	 * Sets the lower bound of the interval
	 * /param s The lower bound
	 */
	void setStart(Evaluable * s);

	/**
	 * Sets the upper bound of the interval
	 * /param e The lower bound
	 */
	void setEnd(Evaluable * e);

	/**
	 * Sets the lower bound of the interval
	 * /param s The lower bound
	 */
	void setStart(double s);

	/**
	 * Sets the upper bound of the interval
	 * /param e The lower bound
	 */
	void setEnd(double e);

	/**
	 * Prints the interval using pddl notation.
	 * /param os The stream where the information will be written.
	 * /indent The number of indentation spaces to leave.
	 */
	virtual void print(ostream * os, int indent) const;

	/**
	 * Returns the object description in an xml document.
	 * @param os The stream to write to.
	 **/
	virtual void toxml(ostream * os) const{
	    XmlWriter * writer = new XmlWriter(os);
	    toxml(writer);
	    writer->flush();
	    delete writer;
	};

	/**
	 * Returns the object description in an xml document.
	 * @param writer the object to write to.
	 **/
	virtual void toxml(XmlWriter * writer) const;

	/**
	 * Make an exact copy of this object
	 */
	TimeInterval * clone(void) const;

	/**
	 * Renames the variables, while at the same time applying
	 * the variable substitutions contained in u.
	 * @param u Structure to store the substitutions we perform
	 * @param undo Structure to be able to undo the changes that are
	 * made during the renaming. May be null.
	 */
	virtual void renameVars(Unifier * u,VUndo * undo);

	/** Given the name of a variable or a constant, returns its associated identifier
	 * !! Does not search terms of type number. If pair<-1,...> is returned it must not be interpreted
	 * as a number but as the element not being found.
	 * @param name the name of the term to look up
	 * @return the pkey of the term
	*/
	virtual pair<int,float> getTermId(const char * name) const;

	/** returns true if the object contains the identifier passed as argument, in
	 * any of its variables or constants.
	 * @param id The identifier of the searched term.
	 * @return true if we contain the searched term identifier.
	 */
	virtual bool hasTerm(int id) const;

	/**
	 * Evaluates when the precondition must be available
	 */
	unsigned int evalStart(const Unifier * context, const State * sta);

	/**
	 * Evaluates until when the precondition must be available
	 */
	unsigned int evalEnd(const Unifier * context, const State * sta);

    private:
	/** After evaluation returns the lower bound of the interval */
	Evaluable * start;
	/** After evaluation returns the upper bound of the interval */
	Evaluable * end;
};

#endif
