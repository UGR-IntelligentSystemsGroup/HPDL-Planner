#ifndef FLUENTCONSTANT_HH
#define FLUENTCONSTANT_HH

#include "core/common/constants.hh"
#include <assert.h>
#include "core/common/evaluable.hh"
#include "core/common/constantsymbol.hh"

using namespace std;

/**
 * This class represents constants that could be
 * used inside arithmetic or comparison
 * expressions. Normally a constant cannot
 * be used inside an arithmetic expression but
 * it could make sense inside a comparison expression.
 */
class FluentConstant :public Evaluable 
{
    public:
        FluentConstant(Engine * e, int id) : SessionObject(e), Evaluable(e) {setId(id);};
        FluentConstant(Engine * e, const pkey * id) : SessionObject(e), Evaluable(e) {setId(id->first);};
        FluentConstant(Engine * e, pkey id) : SessionObject(e), Evaluable(e) {setId(id.first);};
	FluentConstant(Engine * e, const FluentConstant * other) : SessionObject(e), Evaluable(e, other) {value = other->value;};

        inline void setId(int v) {value.first = v; value.second=0;};

        inline int getId(void) const {return value.first;};

        virtual Evaluable * cloneEvaluable(void) const {return new FluentConstant(engine, this);};
	virtual void printEvaluable(ostream * os,int indent=0) const {string s(indent,' '); *os << s << engine->getTermTable()->getTerm(value.first)->getName();};
	virtual void toxmlEvaluable(XmlWriter * writer) const {
	    writer->startTag("fluent")
		->addAttrib("value",engine->getTermTable()->getTerm(value.first)->getName())
		->endTag();
	};
        virtual pkey compGetTermId(const char * name) const {if(strcasecmp(name,engine->getTermTable()->getTerm(value.first)->getName()) == 0) return value ; else return make_pair(-1,0);};
        virtual bool compHasTerm(int i) const {if(value.first==i)return true; else return false;};

	/**
	 * Performs the evaluation of an evaluable object in order to make a 
	 * comparison or an assignment.
	 * In case of error during the evaluation the first element of the returned
	 * pair will have value INT_MAX
	 * @param state The current planning state.
	 * @param contex The planning context.
	 * @return a pkey with the result of the evaluation.
	 */
        virtual pkey eval(const State * state, const Unifier * context) const {return value;};

	/**
	 * Performs the evaluation of an evaluable object in order to make a 
	 * comparison or an assignment. 
	 * This evaluation is special to handle the time points.
	 * In case of error during the evaluation the first element of the returned
	 * pair will have value INT_MAX
	 * @param state The current planning state.
	 * @param contex The planning context.
	 * @param tp It is an output parameter. It will contain a time point if
	 * during the evaluation a reference to that element is found.
	 * (expects it initialized to (-1,0))
	 * @param pol It is an output parameter. If it is true the tp is not affected
	 * by a negative sign, false otherwise. (expects it initialized to true)
	 * @return a pkey with the result of the evaluation.
	 */
        virtual pkey evaltp(const State * state, const Unifier * context, pkey * tp, bool * pol) const {return value;};

	virtual void compRenameVars(Unifier*, VUndo*) {};

	/**
	  @brief Returns true if the term is of the indicated type, false otherwise
	  */
	virtual bool isType(const Type *t) const {for(typecit i=getConstantTypes()->begin(); i!=getConstantTypes()->end(); i++) if((*i)->isSubTypeOf(t)) return true; return false;};

    protected:
	vctype * getConstantTypes(void) const {return engine->getTermTable()->getTerm(value.first)->getTypes();};

	pkey value;
};

#endif

