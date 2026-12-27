// --------------------------------------------------------------------------------------------
// Definition of the SdxLiteral type, which is equivalent to the Literal class for python.
// --------------------------------------------------------------------------------------------

#include "core/common/constants.hh"
#include "bindings/python/pythonWrapper.hh"
#include <structmember.h>
#include "core/lang/literal.hh"
#include "input/papi.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "core/lang/goals/literalgoal.hh"
#include "pyUTable.cpp"
#include "core/planner/plan.hh"
#include "core/engine/engine.hh"
using namespace std;

#ifdef PYTHON_FOUND

/**
 * Structure that defines the type
 */
typedef struct {
    PyObject_HEAD
    Literal * l;  /*The literal l stored in the python object */
} SdxLiteral;

/**
 * Frees the memory occupied by the type
 */
static void SdxLiteral_dealloc(SdxLiteral * self)
{
    delete self->l;
    self->l = 0;
    Py_TYPE(self)->tp_free((PyObject*)self);
}

/**
 * Initialization of the type.
 */
static PyObject * SdxLiteral_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    SdxLiteral *self;

    self = (SdxLiteral *)type->tp_alloc(type, 0);
    self->l = 0;
    return (PyObject *)self;
}

/**
 * Initialization of the structure
 */
static int SdxLiteral_init(SdxLiteral *self, PyObject *args, PyObject *kwds)
{
    Engine * engine = pythonEngine();
    Domain * domain = engine->getDomain();
    PyObject * n;
    const char * name;
    Meta * mt;

    self->l = 0;

    // We capture the initialization given by the user
    if (! PyArg_ParseTuple(args, "O", &n)){
        return -1;
    }

    if(!PyUnicode_Check(n)){
	return -1;
    }

    name = PyUnicode_AsUTF8(n);

    // we look for whether the literal is already defined in the dictionary of
    // literal names (it should be)
    ldictionaryit posit = SearchDictionary(&(domain->ldictionary),name);
    if(posit != (domain->ldictionary).end()) {
	self->l = new LiteralGoal(engine, posit->second,domain->metainfo.size());
	mt = new Meta(name,0,-1);
	domain->metainfo.push_back(mt);
    }
    else
    {
	self->l = new LiteralGoal(engine, posit->second,domain->metainfo.size());
	mt = new Meta(name,0,-1);
	domain->metainfo.push_back(mt);
	(domain->ldictionary).insert(make_pair(self->l->getName(), self->l->getId()));
    }

    return 0;
}

/**
 * print function wrapper.
 */
static PyObject * SdxLiteral_str(SdxLiteral * self){
    PyObject * result;
    ostringstream s;

    if(self->l){
	self->l->printL(&s);
	result = PyUnicode_FromString(s.str().c_str());
    }
    else{
	result = PyUnicode_FromString("");
    }
    return result;
};

static int SdxLiteral_print(SdxLiteral * self, FILE * fp, int flags){
    ostringstream s;

    if(self->l){
	self->l->printL(&s);
	fprintf(fp,"%s",s.str().c_str());
    }
    return 0;
};

/**
 * Change the sign of the literal
 */
static PyObject * SdxLiteral_negate(SdxLiteral * self){
    if(self->l){
	if(self->l->getPol())
	    self->l->setPol(false);
	else
	    self->l->setPol(true);
    }
    return PyLong_FromLong(0);
};

static PyObject * SdxLiteral_add_arg(SdxLiteral * self, PyObject *args){
    PyObject * n;
    SdxTerm * t;
    PyTypeObject * sptr = &SdxTermType;

    if(self->l == NULL)
		return PyLong_FromLong(-1);

    // We capture the initialization given by the user
    if (! PyArg_ParseTuple(args, "O", &n)){
		return PyLong_FromLong(-1);
    }


    if(PyObject_IsInstance(n,(PyObject *) sptr)){
		pkey term = ((SdxTerm *)n)->t;
		self->l->addParameter(term);
    }
    else {
		// If the object is not a term then
		// we try to create one with the given argument.
		// This gives more flexibility to the syntax
		t = PyObject_New(SdxTerm,sptr);
		if(SdxTerm_init(t, args,NULL)){
	    	return PyLong_FromLong(-1);
		}
		pkey term = t->t;
		self->l->addParameter(term);
    }

    return PyLong_FromLong(0);
};

static PyObject * SdxLiteral_set_arg(SdxLiteral * self, PyObject *args){
    PyObject * n;
    SdxTerm * t;
    int pos;
    PyTypeObject * sptr = &SdxTermType;

    if(self->l == NULL)
		return PyLong_FromLong(-1);

    // We capture the initialization given by the user
    if (! PyArg_ParseTuple(args, "iO", &pos, &n)){
		return PyLong_FromLong(-1);
    }


    if(PyObject_IsInstance(n,(PyObject *) sptr)){
		pkey term = ((SdxTerm *)n)->t;
		self->l->setParameter(pos,term);
    }
    else {
		// If the object is not a term then
		// we try to create one with the given argument.
		// This gives more flexibility to the syntax
		t = PyObject_New(SdxTerm,(PyTypeObject *) sptr);
		if(SdxTerm_init(t, args,NULL)){
		    return PyLong_FromLong(-1);
		}
		pkey term = t->t;
		self->l->setParameter(pos,term);
    }

    return PyLong_FromLong(0);
};

/**
 * Gets the literals of the state that unify with self.
 * Self may have variables, therefore it can make unifications.
 */
static PyObject * SdxLiteral_get_unifiers(SdxLiteral * self){
    Engine * engine = pythonEngine();
    Problem * problem = engine->getProblem();
    Plan * plan = engine->getCurrentPlan();
    UnifierTable * ut;
    pair<unsigned int, unsigned int> p(0,0);

    if(self->l == NULL){
	Py_INCREF(Py_None);
	return Py_None;
    }

    if(!problem){
	Py_INCREF(Py_None);
	return Py_None;
    }

    if(!plan->getState()){
	Py_INCREF(Py_None);
	return Py_None;
    }

    // The stored literal can be either a literalgoal or
    // a literaleffect. The only one that is able to extract unifications
    // is the literalgoal, so if I find a literaleffect
    // It is necessary to transform it first.
    if(!self->l->isLEffect()){
	ut = ((LiteralGoal *)self->l)->getUnifiers(plan->getState(),0,true,&p);
    }
    else {
	LiteralGoal * tmp = new LiteralGoal(engine, self->l->getId(),self->l->getMetaId(),self->l->getParameters(),self->l->getPol());
	ut = tmp->getUnifiers(plan->getState(),0,true,&p);
	delete tmp;
    }
    PyObject * n = (PyObject *) PyObject_New(SdxUTable, &SdxUTableType);
    ((SdxUTable *) n)->ut = ut;
    ((SdxUTable *) n)->init = false;

    return n;
}

static PyObject * SdxLiteral_insert_into_state(SdxLiteral * self){
    Engine * engine = pythonEngine();
    Problem * problem = engine->getProblem();
    Plan * plan = engine->getCurrentPlan();

    if(self->l == NULL){
	return PyLong_FromLong(-1);
    }

    if(!problem){
	return PyLong_FromLong(-1);
    }

    if(!plan->getState()){
	return PyLong_FromLong(-1);
    }

    // The only thing we can insert into the state is a literaleffect.
    LiteralEffect * tmp = new LiteralEffect(engine, self->l->getId(),self->l->getMetaId(),self->l->getParameters(),self->l->getPol());
    plan->addToState((LiteralEffect *)tmp);

    return PyLong_FromLong(0);
}

static PyObject * SdxLiteral_delete_from_state(SdxLiteral * self){
    Plan * plan = pythonEngine()->getCurrentPlan();

    if(self->l == NULL){
	return PyLong_FromLong(-1);
    }

    if(!plan){
	return PyLong_FromLong(-1);
    }

    int ret = plan->deleteFromState(self->l->getId(),self->l->getParameters());

    return PyLong_FromLong(ret);

}

static PyMemberDef SdxLiteral_members[] = {
    {NULL}  /* Sentinel */
};


static PyMethodDef SdxLiteral_methods[] = {
    {"str", (PyCFunction)SdxLiteral_str, METH_NOARGS,
	"Return a string representation of the object.",
    },
    {"add_arg", (PyCFunction)SdxLiteral_add_arg, METH_VARARGS,
	"Adds an argument to the literal.",
    },
    {"set_arg", (PyCFunction)SdxLiteral_set_arg, METH_VARARGS,
	"Changes an argument to the literal. The first argument is an integer from 1 to n. The second the new value for the arg.",
    },
    {"negate", (PyCFunction)SdxLiteral_negate, METH_NOARGS,
	"Change the polarity of the literal.",
    },
    {"insert_into_state", (PyCFunction)SdxLiteral_insert_into_state, METH_NOARGS,
	"Inserts this literal in the current state.",
    },
    {"delete_from_state", (PyCFunction)SdxLiteral_delete_from_state, METH_NOARGS,
	"Deletes this literal from the current state.",
    },
    {"get_unifiers", (PyCFunction)SdxLiteral_get_unifiers, METH_NOARGS,
	"Return a list of literals that unify with the self literal.",
    },
    {NULL}  /* Sentinel */
};

static PyTypeObject SdxLiteralType = {
    PyVarObject_HEAD_INIT(NULL, 0)
};

/**
 * Initialization of the module
 */
static void SdxLiteral_initModule(PyObject * m){
    SdxLiteralType.tp_name      = "siadex.SdxLiteral";
    SdxLiteralType.tp_basicsize = sizeof(SdxLiteral);
    SdxLiteralType.tp_dealloc   = (destructor) SdxLiteral_dealloc;
    SdxLiteralType.tp_str       = (reprfunc) SdxLiteral_str;
    SdxLiteralType.tp_flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE;
    SdxLiteralType.tp_doc       = "Siadex literal";
    SdxLiteralType.tp_methods   = SdxLiteral_methods;
    SdxLiteralType.tp_members   = SdxLiteral_members;
    SdxLiteralType.tp_init      = (initproc) SdxLiteral_init;
    SdxLiteralType.tp_new       = SdxLiteral_new;

    if (PyType_Ready(&SdxLiteralType) < 0)
        return;
    Py_INCREF(&SdxLiteralType);
    PyModule_AddObject(m, "SdxLiteral", (PyObject *) &SdxLiteralType);
}

#endif
