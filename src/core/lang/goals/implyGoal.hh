#ifndef IMPLYGOAL
#define IMPLYGOAL

#include "core/common/constants.hh"
#include "core/lang/goals/goal.hh"

using namespace std;

class ImplyGoal: public Goal
{
    public:
	ImplyGoal(Engine * e, Goal * p = 0, Goal * g = 0) : SessionObject(e), Goal(e) {condition=p; goal = g;};
	ImplyGoal(Engine * e, const ImplyGoal * o);
	~ImplyGoal(void) {if(condition) delete condition; if(goal) delete goal;};

	virtual void renameVars(Unifier* u, VUndo* undo);
	virtual pkey getTermId(const char* n) const;
	virtual bool hasTerm(int id) const;
	virtual void print(ostream* out, int nindent) const;
	virtual void toxml(XmlWriter * writer) const;
	virtual Expression* clone(void) const;
	/**
	 * Computes the unifiers for an imply.
	 * An imply does not really generate unifications. When it fails it returns null, when the
	 * imply is true, a unifier table is returned with a single unifier that will be
	 * empty if u is null or a clone of u. 
	 * In case the causal links need to be stored, in the returned unifier
	 * the structure that records the causal links that were needed
	 * to carry out the imply will be stored.
	 * @param state Is the current state of the world.
	 * @param u Is the current unification context.
	 * @param polarity Is the inherited polarity, it keeps track of the nots.
	 * @return See above
	 */
	virtual UnifierTable* getUnifiers(const State* state, const Unifier* u, bool polarity,  pair<unsigned int,unsigned int> * protection) const;
	virtual bool isReachable(ostream* err, bool p) const;

    protected:
	Goal * condition;
	Goal * goal;
};

#endif
