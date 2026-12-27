#ifndef FLUENTVAR_HH
#define FLUENTVAR_HH

#include "core/common/constants.hh"
#include <assert.h>
#include "core/common/evaluable.hh"
#include "core/undo/undoChangeValue.hh"
#include "core/common/variablesymbol.hh"
#include "core/unify/unifier.hh"
#include "core/common/constantsymbol.hh"

using namespace std;

/**
 * This class represents variables that are used inside
 * arithmetic or comparison expressions.
 * It provides the suitable functions to handle them and
 * evaluate them.
 */
class FluentVar :public Evaluable, public ValueChangeable
{
    public:
    /**
     * Constructor
     */
        FluentVar(Engine * e, int id) : SessionObject(e), Evaluable(e) {setId(id);};


        FluentVar(Engine * e, const pkey * id) : SessionObject(e), Evaluable(e) {this->id.first=id->first; this->id.second=id->second;};

    /**
     * Copy constructor.
     */
    FluentVar(Engine * e, const FluentVar * other) : SessionObject(e), Evaluable(e, other) {id = other->id;};

    virtual ~FluentVar(void) 
    {
        // When deleting the fluent, remove the cross references the variable may have.
        if(id.first < -1)
    	engine->getTermTable()->getVariable(id)->removeReference(this);
    };

        inline void setId(int v) {id.first = v; id.second = 0;};

        inline pkey getId(void) const {return id;};

        virtual Evaluable * cloneEvaluable(void) const {return new FluentVar(engine, this);};

    /**
     * Prints the information about the class as text.
     * @param os The output stream.
     * @param indent Number of spaces that will be used at the beginning of each line
     */
    virtual void printEvaluable(ostream * os,int indent=0) const 
    {
        string s(indent,' ');
        if(id.first != -1){
    	 *os << s;
    	 engine->getTermTable()->print(id,os);
        }
        else
    	*os << s << id.second;
    };

    /**
     * Prints the information about the class as text.
     * @param os The output stream.
     * @param indent Number of spaces that will be used at the beginning of each line
     */
        virtual void vcprint(ostream * os, int indent=0) const {printEvaluable(os,indent);};

    /**
     * Prints the information about the class in xml.
     */
    virtual void toxmlEvaluable(XmlWriter * writer) const {
        writer->startTag("fluent")
    	->addAttrib("value",engine->getTermTable()->getTerm(id)->getName())
    	->endTag();
    };

    virtual void vctoxml(XmlWriter * w) const {toxmlEvaluable(w);};

        virtual pkey compGetTermId(const char * name) const {if(id.first < -1 && strcasecmp(name,engine->getTermTable()->getTerm(id)->getName()) == 0) return id; else return make_pair(-1,0);};

        virtual bool compHasTerm(int i) const {if(id.first==i)return true; else return false;};

    virtual void setVar(int pos, pkey &newval)
    {
        id = newval;
    };

    /**
     * This function makes all the variables
     * refer to the same thing. When there is a unification
     * of two variables, both are made to have the same
     * id so that when there is a unification the substitution
     * automatically affects all the variables.
     */
        virtual void compRenameVars(Unifier * u, VUndo * undo) 
    {
        pkey p;

        if(u->getSubstitution(id.first,&p))
        {
    	if(undo)
    	    undo->push_back(new UndoChangeValue(engine, this,0,id,p));
    	id = p;
    	if(p.first < -1)
    	    engine->getTermTable()->getVariable(p)->addReference(new UndoChangeValue(engine, this,0,p,p));
        }
        else
        {
    	//a new entry is created in the term table
    	pkey nv = engine->getTermTable()->addVariable((VariableSymbol *) engine->getTermTable()->getVariable(id)->clone());
    	if(undo)
    	    undo->push_back(new UndoChangeValue(engine, this,0,id,nv));
    	engine->getTermTable()->getVariable(nv)->addReference(new UndoChangeValue(engine, this,0,nv,nv));
    	u->addSubstitution(id.first,nv);
    	id = nv; 
        }
    };

    /**
     * This function is one of the most important of the class.
     * Given a state and a unification context, the function
     * looks in the unification context for any substitution
     * of the variable. If it finds it, it returns that substitution,
     * otherwise it returns an error.
     * @param The current planning state.
     * @param The unification context.
     * @return the pkey that represents the contents of the variable.
     */
        virtual pkey eval(const State * state, const Unifier * context) const 
    {
        static pkey result;

        if(id.first >= -1)
    	return id;

        if(context){
    	if(context->getSubstitution(id.first,&result))
    	    return result;
        }

        return make_pair(INT32_MAX,0);
    };

    /**
     * This function is one of the most important of the class.
     * Given a state and a unification context, the function
     * looks in the unification context for any substitution
     * of the variable. If it finds it, it returns that substitution,
     * otherwise it returns an error.
     * @param state The current planning state.
     * @param contex The planning context.
     * @param tp It is an output parameter. It will contain a time point if
     * during the evaluation a reference to that element is found.
     * @param pol It is an output parameter. If true the tp is not affected
     * by a negative sign, false otherwise.
     * @return a pkey with the result of the evaluation.
     */
        virtual pkey evaltp(const State * state, const Unifier * context, pkey * tp, bool * pol) const 
    {
        static pkey result = make_pair(INT32_MAX,0);

        if(id.first >= -1){
    	// the variable has been substituted by a symbol
    	// or by a number.
    	if(id.first == -1)
    	    return id;
    	else if(isTimePoint(engine, id)){
    	    if(tp->first != -1){
    		*errStream() << "FluentVar:: Error: Two or more time points in the expression are not allowed." << endl;
    		exit(-1);
    	    }
    	    *tp = id;
    	    return result;
    	}
    	else
    	    return id;
        }

        if(context){
    	if(context->getSubstitution(id.first,&result)) {
    	    if(isTimePoint(engine, result)){
    		if(tp->first != -1){
    		    *errStream() << "FluentVar:: Error: Two or more time points in the expression are not allowed." << endl;
    		    exit(-1);
    		}
    		*tp = result;
    		return make_pair(INT32_MAX,0);
    	    }
    	    else {
    		return result;
    	    }
    	}
        }

        return result;
    };

    virtual void compAddType(Type * t) {assert(t != 0);getVarTypes()->push_back(t);};

    virtual void addTypes(const vector<Type *> * vt) {getVarTypes()->insert(getVarTypes()->end(),vt->begin(),vt->end());};

    /**
      @brief Returns the first type of the term. 
      @return the first type or getEndType() if the term is of type object.
      */
    virtual typecit getBeginType(void) const {return getVarTypes()->begin();};

    /**
      @brief Returns an iterator one past the last element. 
      */
    virtual typecit getEndType(void) const {return getVarTypes()->end();};

    /**
      @brief Returns the type pointed to by the iterator. 
      */
    virtual const Type * getType(typecit i) const {return (*i);};

    virtual vctype * getTypes(void) {if(id.first != -1) return engine->getTermTable()->getTerm(id)->getTypes(); else return 0;};

    /**
      @brief Something is of type object if it has no associated types.
      */
    virtual bool isObjectType(void) const {return getVarTypes()->empty();};

    /**
      @brief Returns true if the term is of the given type, false otherwise
      */
    virtual bool isType(const Type *t) const {for(typecit i=getVarTypes()->begin(); i!=getVarTypes()->end(); i++) if((*i)->isSubTypeOf(t)) return true; return false;};

    virtual bool hasType(const Type *t) const {for(typecit i=getVarTypes()->begin(); i!=getVarTypes()->end(); i++) if((*i)->equal(t)) return true; return false;};

    virtual bool hasTypeId(int id) const {for(typecit i=getVarTypes()->begin(); i!=getVarTypes()->end(); i++) if((*i)->getId()== id) return true; return false;};

    /**
      @brief Removes the types associated with the term
      */
    virtual void clearTypes(void) {getVarTypes()->clear();};

    protected:
    vctype * getVarTypes(void) const {return engine->getTermTable()->getTerm(id)->getTypes();};

        pkey id;
};

#endif

