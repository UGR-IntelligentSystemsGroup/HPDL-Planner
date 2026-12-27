#ifndef EXISTSGOAL_H
#define EXISTSGOAL_H

#include "core/common/constants.hh"
#include <assert.h>
#include "core/lang/goals/goal.hh"
#include "core/planner/state.hh"
#include "core/common/header.hh"
#include "core/unify/unifierTable.hh"

using namespace std;

class State;

class ExistsGoal : public Goal, public ParameterContainer
{
    public:

        /**
          @brief Constructor.
         */
        ExistsGoal(Engine * e, Goal *g, bool polarity=true);

        ExistsGoal(Engine * e, Goal *g, bool polarity, const KeyList * p);

	ExistsGoal(Engine * e, const ExistsGoal * g);

	explicit ExistsGoal(Engine * e = 0);

        /**
          @brief Returns the goal of the forall.
         */
        inline Goal * getGoal() const {return goal;};

        /**
          @brief Sets the goal of the forall.
          @param g the new goal.
         */
        inline void setGoal(Goal * g) {goal = g;};

        /**
          @brief Destructor
         */
        virtual ~ExistsGoal() {if(goal) delete goal;};

        virtual bool isExistsGoal(void) const {return true;};

        /**
          @brief makes an exact copy of this.
         */
        virtual Expression * clone(void) const;

        /**
          @brief Prints the content of the object.
          @param indent the number of spaces to leave before the string.
          @param os An output stream, the standard output by default.
         */
        virtual void print(ostream * os, int indent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

        virtual void toxml(XmlWriter * writer) const;

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

        virtual pkey getTermId(const char * name) const;

        bool hasTerm(int id) const;

        void renameVars(Unifier * u, VUndo * undo);

        virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, Protection * protection) const;

	virtual bool isReachable(ostream * err, bool inheritPolarity) const {return goal->isReachable(err,true);};

    protected:

        /**< @brief forall structure: (forall <parameters> <goal>) */

        Goal *goal;         /**< @brief Goal that all the objects in a state
                              having the same types as the parameters of the forall must satisfy */

        /**
          @brief Returns all the possible unifications of the variables of the forall with the
          state sta (the type of the parameters is looked at)
         */
	void test(const State * sta, Unifier * context, UnifierTable * ut, bool inheritPolarity, Protection * p, int pos) const;

};

#endif
