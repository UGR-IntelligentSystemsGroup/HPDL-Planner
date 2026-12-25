#ifndef FLUENTEFFECT
#define FLUENTEFFECT

#include "core/common/constants.hh"
#include "core/lang/effects/effect.hh"
#include "core/lang/function.hh"
#include "core/common/evaluable.hh"
#include "core/lang/fluentLiteral.hh"
#include "core/constraints/timeStamped.hh"

enum FOperation {FASSIGN,FSCALEUP,FSCALEDOWN,FINCREASE,FDECREASE};

/**
 * This class defines operations performed on objects of fluent type
 * like assign, increase or decrease
 */
class FluentEffect: public Effect, public TimeStamped
{
    public:
	/**
	 * Default constructor
	 */
	FluentEffect(Engine * e, FOperation o, FluentLiteral * fhead, Evaluable * fexp);

	/**
	 * The copy constructor
	 */
	FluentEffect(Engine * e, const FluentEffect * fo);

	/**
	 * Class destructor.
	 */
	virtual ~FluentEffect(void) {delete f; delete exp;}

	inline void setOperation(FOperation o) {op = o;};
	inline FOperation getOperation(void) {return op;};

	inline void setFunction(FluentLiteral * f) {this->f = f;};
	inline FluentLiteral * getFunction(void) {return f;};

	inline void setExpression(Evaluable * exp) {this->exp = exp;};
	inline Evaluable * getExpression(void) {return exp;};

	virtual bool isFluentEffect(void) const {return true;};
	virtual bool apply(State *sta, VUndo * u, Unifier * uf);
	virtual bool provides(const Literal *) const;

	virtual void print(ostream * out, int indent=0) const;
	virtual void toxml(XmlWriter * writer) const;
	virtual Expression * clone(void) const {return new FluentEffect(engine, this);};

	virtual void renameVars(Unifier * u,VUndo * undo);
	virtual pkey getTermId(const char * name) const;
	virtual bool hasTerm(int id) const;

	virtual const char * printOperation(void) const;


    protected:
	// the operator to perform
	FOperation op;
	// the literal to perform it on
	FluentLiteral * f;
	// the expression whose result we will operate with
	Evaluable * exp;
};

#endif
