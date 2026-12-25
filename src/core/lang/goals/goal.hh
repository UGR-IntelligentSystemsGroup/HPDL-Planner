#ifndef GOAL_HH
#define GOAL_HH
using namespace std;

#include "core/common/constants.hh"
#include "core/unify/unifier.hh"
#include "core/common/variablesymbol.hh"
#include "core/common/termTable.hh"
#include "core/common/expression.hh"
#include "core/unify/unifierTable.hh"
#include "core/constraints/timeInterval.hh"


/**
 * @author  Oscar
 * @description This class represents the base for all possible goals of the planner.
 */

class State;

class Goal : public Expression
{
    public:

	/**
	 * Default constructor
	 */
	explicit Goal(Engine * e = 0) : SessionObject(e), Expression(e) {polarity = true;time=0;};

	/**
	 * Copy constructor.
	 * Note that this class is abstract.
	 * /param other The precondition we want to copy.
	 */
	Goal(Engine * e, const Goal * other) : SessionObject(e), Expression(e) {
	    polarity = other->polarity;
	    if(other->time)
		time = other->time->clone();
	    else
		time =0;
	};

	virtual ~Goal(void) {};

	virtual bool isLiteral(void) const {return false;};
	virtual bool isAndGoal(void) const {return false;};
	virtual bool isOrGoal(void) const {return false;};
	virtual bool isImplyGoal(void) const {return false;};
	virtual bool isForallGoal(void) const {return false;};
	virtual bool isExistsGoal(void) const {return false;};
	virtual bool isGoal(void) const {return true;};
	virtual bool isComparationGoal(void) const {return false;};
	virtual bool isFunction(void) const {return false;};
	virtual bool isCutGoal(void) const {return false;};
	virtual bool isSortGoal(void) const {return false;};
	virtual bool isBoundGoal(void) const {return false;};

	/**
	 * Checks whether the precondition is timed
	 */
	inline bool isTimed(void) const {return time != 0;};

	/**
	  @brief We assign a new sign to the literal.
	  @param s: New sign.
	  */
	inline void setPolarity(bool s) {polarity=s;};

	/**
	  @brief We read the current sign of the literal.
	  @return The sign.
	  */
	inline bool getPolarity(void) const {return polarity;};

	/**
	  @brief Given a state and a precondition, all possible unifications are computed.
	  @param context, substitutions made previously, it can be left as null. For example in the case
	  of (and (l1 ?x ?y) (l2 ?x ?w)), the possible substitution of ?x made during the unification of l1 must be taken
	  into account for the unification of l2.
	  @param state The current state the world is in.
	  @param inheritPolarity Must be initialized to true, it carries recursively whether the polarity is positive
	  or negative (whether the literal is negated or not)
	  @return The result is returned in a table of unifiers.
	  */
	virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, pair<unsigned int,unsigned int> * protection) const { return NULL; };

	/**
	 * Checks in a very simple way whether the precondition is reachable.
	 * This function is used by the parser to do a reachability analysis
	 * that is very simple too.
	 * /param err Stream to which the error messages will be shown in case they
	 * occur.
	 * /param pol Polarity inherited from the goals containing me
	 */
	virtual bool isReachable(ostream * err, bool pol) const { return false; };

	/**
	 * Sets the timing for the expression.
	 * Use with care, it is a function for internal use.
	 * The timing must keep the same
	 * scope as the variables used in the effect.
	 * /param ts The new timing
	 */
	inline void setTime(TimeInterval * ts) {time = ts;};

	/**
	 * Gets the timing of the expression.
	 */
	inline const TimeInterval * getTime(void) const {return time;};

    protected:
	/** Structure that keeps the timing */
	TimeInterval * time;

	bool polarity; /**< @brief The sign of the literal */
};

/**
 * Definition of a constant iterator for a vector of Goal *
 */
typedef vector<Goal *>::const_iterator goalcit;

/**
 * Definition of an iterator for a vector of Goal *
 */
typedef vector<Goal *>::iterator goalit;
#endif
