/**
 * This module implements an api for siadex, with functionality that can be
 * used inside the embedded python within the domain definition
 * of the planner.
 */

#include "core/common/constants.hh"
#include "bindings/python/pythonWrapper.hh"
#include "input/papi.hh"
#include "core/engine/engine.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "core/lang/goals/literalgoal.hh"
#include <structmember.h>
#include "pyLiteral.cpp"
using namespace std;

#ifdef PYTHON_FOUND

/**
 * Returns information with the version of the SIADEX planner.
 * Takes no arguments.
 */
static PyObject* siadex_ver(PyObject *self, PyObject *args) {
    if(!PyArg_ParseTuple(args, ":numargs"))
        return NULL;
    return Py_BuildValue("s", pythonEngine()->getAPI()->ver());
};

/**
 * Builds a literal from a list of elements taken
 * from python. The list starts with a string that corresponds
 * to the name of the literal. The remaining elements are terms, which
 * can be numbers or strings (which will be treated as symbols). The
 * None element is treated as a free variable (only goals can
 * have free variables).
 * The effect flag controls whether a LiteralEffect or a LiteralGoal is built
 * and it is for internal use.
 */
static Literal * buildLiteral(PyObject * args, bool effect){
    Engine * engine = pythonEngine();
    Domain * domain = engine->getDomain();
    TermTable * termtable = engine->getTermTable();
    ostream * err = PythonWrapper::errOf();
    PyObject * o, * e;
    const char * name;
    Literal * lit=0;
    Meta * mt = 0;

    if(!PyArg_ParseTuple(args, "O",&o))
	return 0;

    if(PyTuple_Check(o)){
	int l = PyTuple_Size(o);
	if(l <= 0)
	    return 0;

	// Take item 0, which must be the name of the literal
	e = PyTuple_GetItem(o,0);
	if(e == NULL)
	    return 0;

	if(!PyUnicode_Check(e)){
	    return 0;   // PyTuple_GetItem returns a borrowed reference
	}

	name = PyUnicode_AsUTF8(e);

	// look whether the literal is already defined in the dictionary of
	// literal names (it should be)
	ldictionaryit posit = SearchDictionary(&(domain->ldictionary),name);
	if(posit != (domain->ldictionary).end()) {
	    if(effect)
		lit = new LiteralEffect(engine, posit->second,domain->metainfo.size());
	    else
		lit = new LiteralGoal(engine, posit->second,domain->metainfo.size());
	    mt = new Meta(name,0,-1);
	    domain->metainfo.push_back(mt);
	}
	else
	{
	    if(effect)
		lit = new LiteralEffect(engine, engine->takeId(),domain->metainfo.size());
	    else
		lit = new LiteralGoal(engine, posit->second,domain->metainfo.size());
	    mt = new Meta(name,0,-1);
	    domain->metainfo.push_back(mt);
	    (domain->ldictionary).insert(make_pair(lit->getName(), lit->getId()));
	}

	// Traverse the rest of the possible arguments building
	// the different constants.
	for(int i=1;i<l;i++){
	    e = PyTuple_GetItem(o,i);
	    if(e == NULL){
		return 0;
	    }

	    // check whether it is a float
	    if(PyFloat_Check(e)){
		lit->addParameter(make_pair(-1,(float)PyFloat_AsDouble(e)));
	    }
	    // check whether it is an integer
	    else if(PyLong_Check(e)){
		lit->addParameter(make_pair(-1,(float)PyLong_AsLong(e)));
	    }

	    // finally check whether it is a string, in which
	    // case the corresponding symbol must be extracted
	    else if(PyUnicode_Check(e)){
		name = PyUnicode_AsUTF8(e);

		// the constant should have been defined previously, otherwise
		// it is an error
		ldictionaryit posit = (domain->cdictionary).find(name);
		if(posit != (domain->ldictionary).end()) {
		    // return the pkey of the constant
		    lit->addParameter(make_pair((*posit).second, 0));
		}
		else {
                    *err << "Python warning: Undefined constant `" << name;
                    *err << "'. While creating literal: " << lit->getName() << endl;
                    ConstantSymbol * n = new ConstantSymbol(engine, name,-1);
                    n->setLineNumber(0);
                    n->setFileId(-1);
                    lit->addParameter(termtable->addConstant(n));
		}
	    }
	    else if(e == Py_None && !effect){
		int n = domain->metainfo.size();
		ostringstream s;
		s << "?v" << n;
		VariableSymbol * v = new VariableSymbol(engine, -1,n);
		Meta * mt = new Meta(s.str().c_str(),0,-1);
		pkey id = termtable->addVariable(v);
		domain->metainfo.push_back(mt);
		lit->addParameter(id);
	    }

	    else {
		return 0;
	    }
	}
    }
    else
	return 0;

    return lit;
};

/**
 * Builds a literal, a tuple is passed as argument
 * in which the first element is the identifier of the literal
 * and the rest are constants. The literal is added to the state
 * as if it were defined in the initial state.
 * Returns 0 on success. Another number otherwise.
 */
static PyObject * add_literal(PyObject * self, PyObject * args){
    Engine * engine = pythonEngine();
    LiteralEffect * lit = (LiteralEffect *) buildLiteral(args,true);
    if(lit == 0)
	return Py_BuildValue("i", -1);
    engine->getCurrentPlan()->addToState(lit);
    return Py_BuildValue("i", 0);
}

/**
 * Receives as input a list of elements where the first is the
 * name of the literal and the rest are the arguments. If any of the
 * arguments is None, it is considered a free variable with which
 * unification can be performed.
 * Returns a list of lists, with the result of the unification,
 * or an empty list if there was no unification or there was a problem.
 */
static PyObject * get_lunifiers(PyObject * self, PyObject * args){

    Engine * engine = pythonEngine();
    pair<unsigned int, unsigned int> p(0,0);
    UnifierTable * ut;
    LiteralGoal * lit = (LiteralGoal *) buildLiteral(args,false);
    if(lit == 0)
	return Py_BuildValue("()");
    ut = lit->getUnifiers(engine->getCurrentPlan()->getState(),0,true,&p);
    ut->print(&cerr);
    delete ut;
    return Py_BuildValue("()");
}

static PyMethodDef SiadexMethods[] = {
    {"ver", siadex_ver, METH_VARARGS,
     "Return a string with version information about siadex."},
    {"add_literal", add_literal, METH_VARARGS,
     "Add a tuple containing a literal to the current state. Returns 0 on success."},
    {"get_lunifiers", get_lunifiers, METH_VARARGS,
     "Given an unifier in the form (literal [, arg1, ... , argN]) where argx is a number or string or None. Returns a list of literals that unify in te current state."},
    {NULL, NULL, 0, NULL}
};

#endif
