#ifndef FORALLGOAL_H
#define FORALLGOAL_H

#include "core/common/constants.hh"
#include <assert.h>
#include "core/lang/goals/goal.hh"
#include "core/planner/state.hh"
#include "core/common/header.hh"
#include "core/unify/unifierTable.hh"

using namespace std;

class State;

class ForallGoal : public Goal, public ParameterContainer
{
    public:

        /**
          @brief Constructor.
         */
        ForallGoal(Engine * e, Goal *g, bool polarity=true);

        ForallGoal(Engine * e, Goal *g, bool polarity, const KeyList * p);

	ForallGoal(Engine * e, const ForallGoal * g);

	explicit ForallGoal(Engine * e = 0);

        /**
          @brief Returns the goal of the forall.
         */
        inline Goal * getGoal() const {return goal;};

        /**
          @brief Edits the goal of the forall.
          @param g the new goal.
         */
        inline void setGoal(Goal * g) {goal = g;};

        /**
          @brief Destructor
         */
        virtual ~ForallGoal() {if(goal) delete goal;};

        virtual bool isForallGoal(void) const {return true;};

        /**
          @brief makes an exact copy to this.
         */
        virtual Expression * clone(void) const;

        /**
          @brief Prints the contents of the object.
          @param indent the number of spaces to leave before the string.
          @param os An output stream, standard output by default.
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

        /**< @brief Structure of the forall: (forall <parameters> <goal>) */

        Goal *goal;         /**< @brief Goal that all objects in a state must satisfy
                              that have the same types as the parameters of the forall */

        /**
          @brief Returns all the possible unifications of the variables of the forall with the
          state sta (the type of the parameters is checked)
         */
        bool test(const State * sta, Unifier * context, bool inheritPolarity, Protection * p, int pos) const;

};

#endif
