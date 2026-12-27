#ifndef FLUENT_LITERAL_HH
#define FLUENT_LITERAL_HH

#include "core/common/constants.hh"
#include "core/lang/literal.hh"
#include "core/common/evaluable.hh"
#include "core/planner/state.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/domain/problem.hh"

using namespace std;

class Function;

/**
 * This function represents the so-called fluents in PDDL.
 * A fluent is a literal of the form (head par1, ... , parn)
 * that behaves similarly to a variable.
 * An example of a fluent could be: (distancia granada motril)
 * which would contain the value 50.
 * Fluent literals can be resolved on evaluation in three ways:
 * - By means of an axiom.
 * - By means of a fluent stored in the state.
 * - Using a Python definition.
 */
class FluentLiteral: public Evaluable, public Literal 
{
    public:
	FluentLiteral(Engine * e, const FluentLiteral * o) : SessionObject(e), Evaluable(e, o), Literal(e, o) {};
	FluentLiteral(Engine * e, int id, int mid) : SessionObject(e), Evaluable(e), Literal(e, id,mid) {};
	virtual ~FluentLiteral(void) {};
	virtual Evaluable * cloneEvaluable(void) const;
	virtual Literal * cloneL(void) const;
	virtual void printEvaluable(ostream * os, int indent=0) const;
	virtual void vcprint(ostream * os, int indent=0) const {printEvaluable(os,indent);};
	virtual void toxmlEvaluable(XmlWriter * writer) const;
	virtual pkey compGetTermId(const char * name) const;
	virtual bool compHasTerm(int id) const;
	virtual void compRenameVars(Unifier * u, VUndo * undo);
	virtual pkey eval(const State* sta, const Unifier* u) const {return eval(sta,u,0);};
	virtual pkey evaltp(const State* sta, const Unifier* u, pkey * tp, bool * pol) const;
	virtual pkey eval(const State* sta, const Unifier* u, Function ** f) const;
	virtual bool isType(const Type * t) const;
	virtual const char * toString(void) const {static string s; ostringstream os; printEvaluable(&os,0); s = os.str(); return s.c_str();}; 
	virtual void printL(ostream * os, int indent=0) const {printEvaluable(os,indent);};
	virtual void toxmlL(XmlWriter * writer) const {toxmlEvaluable(writer);};
	virtual bool getPol(void) const {return true;};
	virtual void setPol(bool t){};
	virtual void vctoxml(XmlWriter * w) const {toxmlL(w);};
	virtual bool isFluentLiteral(void) const {return true;}; 
};

#endif
