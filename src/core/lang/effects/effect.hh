#ifndef EFFECT_HH
#define EFFECT_HH
using namespace std;

#include "core/common/constants.hh"
#include "core/common/termTable.hh"
#include "core/planner/state.hh"
#include "core/common/expression.hh"
#include "core/constraints/timeInterval.hh"

/**
* @description This class represents the base for all possible effects of the planner.
*/

class Effect :public Expression
{
    public:
	Effect(Engine * e = 0) : SessionObject(e), Expression(e) {};
	Effect(Engine * e, const Effect * o) : SessionObject(e), Expression(e) {};
	virtual ~Effect(void) {};
	virtual bool isAndEffect(void) const {return false;};
	virtual bool isForallEffect(void) const {return false;};
	virtual bool isLiteralEffect(void) const {return false;};
	virtual bool isEffect(void) const {return true;};
	virtual bool isFluentEffect(void) const {return false;};
	virtual bool isWhenEffect(void) const {return false;};

	/**
	  @brief Applies the effect on state sta. All inheritors must
	  implement this method
	  @param sta The current state.
	  @param u Vector to store the information needed to undo the
	  changes.
	  @param uf Stores a unifier, which may be null, if it is
	  not null it will be used to store causal link dependencies.
	  @return true on success, false otherwise.
	  */
	virtual bool apply(State *sta, VUndo * u, Unifier * uf) { return NULL; };

	/**
	 * Analyses whether the effect is able to generate a needed
	 * literal. This function implements a very simple reachability
	 * analysis used by the parser.
	 * /param l The literal to check
	 */
	virtual bool provides(const Literal * l) const { return NULL; };

};

typedef vector<Effect *>::const_iterator effectcit;
typedef vector<Effect *>::iterator effectit;
#endif
