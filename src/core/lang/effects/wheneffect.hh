#ifndef WHENEFFECT_H
#define WHENEFFECT_H

#include "core/common/constants.hh"
#include <assert.h>
#include "core/lang/effects/effect.hh"
#include "core/planner/state.hh"
#include "core/lang/goals/goal.hh"
#include "core/lang/effects/effect.hh"
#include "core/unify/unifierTable.hh"

using namespace std;

class State;

class WhenEffect : public Effect
{
    public:

	/**
	  @brief Constructor.
	  */
	WhenEffect(Engine * e, const WhenEffect *eff);
	WhenEffect(Engine * e, Goal *g, Effect *eff);

	/**
	  @brief Returns the goal of the when.
	  */
	inline Goal * getGoal(void) const {return goal;};

	/**
	  @brief Returns the effect of the when.
	  */
	inline Effect * getEffect(void) const {return effect;};

	/**
	  @brief Edits the goal of the when.
	  @param g the new goal.
	  */
	inline void setGoal(Goal * g) {goal = g;};

	/**
	  @brief Edits the effect of the when.
	  @param e the new effect.
	  */
	inline void setEffect(Effect * e) {effect = e;};

	/**
	  @brief Destructor
	  */
	virtual ~WhenEffect(void);

	virtual bool isWhenEffect(void) const {return true;};

	/**
	  @brief makes an exact copy to this.
	  */
	virtual Expression * clone(void) const;

	/**
	  @brief Prints the content of the object.
	  @param indent the number of spaces to leave before the string.
	  @param os An output stream, standard output by default.
	  */
	virtual void print(ostream * os, int nindent=0) const;

	virtual void toxml(XmlWriter * writer) const;

	virtual pkey getTermId(const char * name) const;

	virtual bool hasTerm(int id) const;

	virtual void renameVars(Unifier * u, VUndo * undo);

	virtual bool apply(State *sta, VUndo * u, Unifier * uf);

	virtual bool provides(const Literal*) const;

    protected:

	/**< @brief Structure of the when: (when <goal> <effect>) */

	Goal *goal;         /**< @brief Goal that must be fulfilled to apply the effect */
	Effect *effect;     /**< @brief Effect to apply if the goal is fulfilled */
};

#endif
