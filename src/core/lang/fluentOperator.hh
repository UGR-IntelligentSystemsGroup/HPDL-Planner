#ifndef FLUENT_OPERATOR_HH
#define FLUENT_OPERATOR_HH

#include "core/common/constants.hh"
#include "core/domain/domain.hh"
#include "core/common/evaluable.hh"

using namespace std;

enum Operation {OADD,OSUBSTRACT,OTIMES,ODIVIDE,UABS,USQRT,OPOW};

/**
 * This class represents the binary arithmetic operations that
 * are carried out between two numeric expressions.
 */
class FluentOperator: public Evaluable
{
    public:
	FluentOperator(Engine * e, Operation o) : SessionObject(e), Evaluable(e) {first=0;second=0;op=o;tnumber = engine->getDomain()->getModificableType(0);};

	FluentOperator(Engine * e, const FluentOperator * other);

	/**
	  @brief sets the first element to perform the operation
	  */
	virtual void setFirst(Evaluable* first) {this->first = first;};

	/**
	  @brief sets the second element to perform the operation
	  */
	virtual void setSecond(Evaluable* second) {this->second = second;};

	/**
	  @brief sets the first element to perform the operation
	  */
	virtual const Evaluable*  getFirst(void) const {return first;};

	/**
	  @brief sets the second element to perform the operation
	  */
	virtual const Evaluable* getSecond(void) const {return second;};

	virtual void setOperator(Operation o) {op = o;};

	virtual Operation getOperator(void) const {return op;};

	const char * printOp(Operation c) const;

	void printEvaluable(ostream * os, int indent) const;

	void toxmlEvaluable(XmlWriter * writer) const;

	void compRenameVars(Unifier * u, VUndo * undo);

	bool compHasTerm(int id) const;

	pkey compGetTermId(const char * name) const;

	Evaluable * cloneEvaluable(void) const;

	virtual pkey eval(const State * state, const Unifier * u) const;

	virtual pkey evaltp(const State * state, const Unifier * u, pkey * tp, bool * p) const;

	virtual bool isType(const Type * t) const {return tnumber->isSubTypeOf(t);};

    protected:
	/** The first operand */
	Evaluable * first;
	/** The second operand */
	Evaluable * second;
	/** The operator */
	Operation op;
	/** The resulting type of the operation (numeric) */
	const Type * tnumber;
};
#endif
