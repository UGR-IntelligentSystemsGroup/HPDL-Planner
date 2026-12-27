#ifndef FLUENTNUMBER_HH
#define FLUENTNUMBER_HH

using namespace std;

#include "core/common/constants.hh"
#include <assert.h>
#include "core/common/evaluable.hh"
#include "core/domain/domain.hh"
#include "input/papi.hh"

/**
 * This class represents a simple number, which
 * can be used inside arithmetic operations
 * or comparisons.
 */
class FluentNumber :public Evaluable 
{
    public:
	/**
	 * Class constructor.
	 */
        FluentNumber(Engine * e, pkey val) : SessionObject(e), Evaluable(e) {setValue(val); type = engine->getDomain()->getModificableType(0);};

	/**
	 * Class constructor.
	 */
        FluentNumber(Engine * e, double v) : SessionObject(e), Evaluable(e) {value.first= -1; value.second=v; type = engine->getDomain()->getModificableType(0);};

	/**
	 * Copy constructor.
	 */
	FluentNumber(Engine * e, const FluentNumber * other) : SessionObject(e), Evaluable(e, other) {value = other->value; type = engine->getDomain()->getModificableType(0);};

	/**
	 * Class destructor.
	 */
	virtual ~FluentNumber(void) {};

	/**
	 * Sets the value of the fluent.
	 * @param v The new value.
	 */
        inline void setValue(pkey v) {value = v;};

	/**
	 * Returns the value contained by the fluent.
	 * @return the pkey of the contained object.
	 */
        inline pkey getValue(void) const {return value;};

	/**
	 * Makes a clone of this.
	 * @return an exact copy of this.
	 */
        virtual Evaluable * cloneEvaluable(void) const {return new FluentNumber(engine, this);};

	/**
	 * Prints in text the information about the class.
	 * @param os The output stream.
	 * @param indent Number of spaces to be used at the beginning of each line
	 */
	virtual void printEvaluable(ostream * os,int indent=0) const {string s(indent,' '); *os << s << value.second;};

	/**
	 * Prints in xml the information about the class.
	 * @param os The output stream.
	 * @param indent Number of spaces to be used at the beginning of each line
	 */
	virtual void toxmlEvaluable(XmlWriter * writer) const {
	    writer->startTag("fluent")
		->addAttrib("value",value.second)
		->endTag();
	};

        virtual pkey compGetTermId(const char * name) const {return make_pair(-1,0);};
        virtual bool compHasTerm(int id) const {return false;};
        virtual void compRenameVars(Unifier * u, VUndo * undo) {};

	/**
	 * Returns the result of the class evaluation.
	 * @param state the current state.
	 * @param context The unification context.
	 * @return The result of the unification.
	 */
        virtual pkey eval(const State * state, const Unifier * context) const {return value;};


	/**
	 * Returns the result of the class evaluation.
	 * This evaluation is slightly different in the sense that it is intended
	 * to work with the temporal constraints imposed on
	 * the tasks. A different treatment is done to handle the time points.
	 * @param state The current planning state.
	 * @param contex The planning context.
	 * @param tp It is an output parameter. It will contain a time point if
	 * during the evaluation a reference to that element is found.
	 * @param pol It is an output parameter. If it is true the tp is not affected
	 * by a negative sign, false otherwise.
	 * @return a pkey with the result of the evaluation.
	 */
        virtual pkey evaltp(const State * state, const Unifier * context, pkey * tp, bool * pol) const {return value;};

	/**
	 * Checks whether the instance is of the given type
	 * @return true in the affirmative case
	 */
	virtual bool isType(const Type * t) const {return type->isSubTypeOf(t);};

	/**
	 * Used to identify the instances as being of fluent type. 
	 * @return always true
	 */
	virtual bool isFluentNumber(void) const {return true;};

    protected:
	/** This is the value stored in the fluent. */
        pkey value;
	/** The type of the fluent, generally it will be number. */
	const Type * type;
};

#endif

