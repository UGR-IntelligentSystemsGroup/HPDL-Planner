
#ifndef CONTAINERGOAL_HH
#define CONTAINERGOAL_HH

#include "core/common/constants.hh"
#include "core/lang/goals/goal.hh"

using namespace std;

/**
  * @author  Oscar
  @description This class represents the base for all possible planner goals.
*/

class ContainerGoal : public Goal
{
    public:
	explicit ContainerGoal(Engine * e = 0) : SessionObject(e), Goal(e) {};
	ContainerGoal(Engine * e, const Goal * o) : SessionObject(e), Goal(e, o) {};

        virtual void addGoal(const Goal * g) = 0;

        virtual void addGoalByRef(Goal * g) = 0;

	virtual ~ContainerGoal(void) {};
};

#endif
