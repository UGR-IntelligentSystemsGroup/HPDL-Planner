#ifndef PROBLEM_H
#define PROBLEM_H
#include "core/common/constants.hh"
#include <list>
#include "core/htn/tasknetwork.hh"
#include "core/planner/state.hh"
#include "input/papi.hh"
#include "core/common/meta.hh"

using namespace std;

class Problem : public SessionObject
{
    public:

	/**
	  @brief Constructor
	  */
	Problem(const Domain * domain);

	/**
	  @brief Destructor
	  */
	virtual ~Problem(void);

	inline void setInitialGoal(TaskNetwork * g) {this->tasknetwork= g;};

	inline isit addToInitialState(Literal * l) {return state->addLiteral(l);};

	inline const char * getName(void) const {return name.c_str();};

	inline void setProblemName(const char * n) {name = n;};

	/**
	 * @brief Returns a pointer to the initial state of the problem.
	 */
	inline const State * getInitialState(void) const {return state;};

	/**
	 * Returns the goal task network to solve.
	 */
	inline const TaskNetwork * getInitialGoal(void) const {return tasknetwork;};

	/**
	 * Meta-information associated with the problem
	 **/
	Meta meta;

	// Different configuration flags.

	/** Selected time unit */
	TimeUnit FLAG_TIME_UNIT;

	/** When the plan starts */
	time_t FLAG_TIME_START;

	/** What time format is used for printing */
	string TFORMAT;

	/** Control of the time-horizon */
	int MAX_THORIZON;
	int REL_THORIZON;

    protected:
	/** Structure for the initial state */
	State * state;

	/** Structure that holds information about the initial task network */
	TaskNetwork * tasknetwork;

	/** Name of the problem */
	string name;
};

#endif
