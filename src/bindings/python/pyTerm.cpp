// --------------------------------------------------------------------------------------------
// Definition of the SdxTerm type, which is the equivalent of Term for python.
// --------------------------------------------------------------------------------------------

#include "core/common/constants.hh"
#include "bindings/python/pythonWrapper.hh"
#include "input/papi.hh"
#include "core/domain/domain.hh"
#include "core/common/type.hh"
#include <structmember.h>
#include "core/common/constantsymbol.hh"
#include "core/common/variablesymbol.hh"
#include "core/engine/engine.hh"
using namespace std;

#ifdef PYTHON_FOUND

/**
 * Structure that defines the type
 */
typedef struct {
    PyObject_HEAD
    pkey t;
} SdxTerm;

/**
 * Free the memory occupied by the type
 */
static void SdxTerm_dealloc(SdxTerm * self)
{
    Py_TYPE(self)->tp_free((PyObject*)self);
}


/**
 * Initialization of the type.
 */
static PyObject * SdxTerm_new(PyTypeObject *type, PyObject *args, PyObject *kwds)
{
    SdxTerm *self;
    self = (SdxTerm *)type->tp_alloc(type, 0);
    self->t = make_pair(-1,0);
    return (PyObject *)self;
}

/**
 * Initialization of the structure
 */
static int SdxTerm_init(SdxTerm *self, PyObject *args, PyObject *kwds)
{
    Engine * engine = pythonEngine();
    Domain * domain = engine->getDomain();
    TermTable * termtable = engine->getTermTable();
    ostream * err = PythonWrapper::errOf();
    PyObject *n;
    const char * name;

    // We capture the initialization given by the user
    if (! PyArg_ParseTuple(args, "O", &n)){
        return -1;
    }

    if(PyUnicode_Check(n)){
	// Get the name
	name = PyUnicode_AsUTF8(n);
	// Find out whether it is a variable or a symbol.
	if(name[0] == '?'){
	    // It is a variable
	    int n = domain->metainfo.size();
	    VariableSymbol * v = new VariableSymbol(engine, -1,n);
	    Meta * mt = new Meta(name,0,-1);
	    self->t = termtable->addVariable(v);
	    domain->metainfo.push_back(mt);
	}
	else{
	    // It is a symbol
	    // the constant should have been defined beforehand, otherwise
	    // it is an error
	    ldictionaryit posit = (domain->cdictionary).find(name);
	    if(posit != (domain->ldictionary).end()) {
		// return the pkey of the constant
		self->t = make_pair((*posit).second, 0);
	    }
	    else {
                *err << "Python warning: Undefined constant `" << name;
                *err << "'. During term initialization. " << endl;
                ConstantSymbol * n = new ConstantSymbol(engine, name,-1);
                n->setLineNumber(0);
                n->setFileId(-1);
                self->t = termtable->addConstant(n);
	    }
	}
    }
    // check whether it is a float
    else if(PyFloat_Check(n)){
	self->t = make_pair(-1,(float)PyFloat_AsDouble(n));
    }
    // check whether it is an integer
    else if(PyLong_Check(n)){
	self->t = make_pair(-1,(float)PyLong_AsLong(n));
    }
    else{
	return -1;
    }

    return 0;
}

/**
 * Initialization of the structure
 */
static PyObject * SdxTerm_set_type(SdxTerm *self, PyObject *args, PyObject *kwds)
{
    Engine * engine = pythonEngine();
    Domain * domain = engine->getDomain();
    TermTable * termtable = engine->getTermTable();
    PyObject *n;
    const char * name;

    // Check whether I am a variable; if I am not, a type cannot be added to me
    if(!termtable->isVariable(self->t)){
        return PyLong_FromLong(-1);
    };

    // We capture the initialization given by the user
    if (! PyArg_ParseTuple(args, "O", &n)){
        return PyLong_FromLong(-1);
    }

    if(PyUnicode_Check(n)){
	// Get the name
	name = PyUnicode_AsUTF8(n);
	// Now look for a type with that name
	Type * t = domain->getModificableType(name);
	if(!t)
	    return PyLong_FromLong(-1);
	VariableSymbol * v = termtable->getVariable(self->t);
	v->addType(t);
    }
    else{
        return PyLong_FromLong(-1);
    }
    return PyLong_FromLong(0);
};

/**
 * print function wrapper.
 */
static PyObject * SdxTerm_str(SdxTerm * self){
    PyObject * result;
    ostringstream s;

    PrintKey pk = PrintKey(&s, pythonEngine());
    pk(self->t);
    result = PyUnicode_FromString(s.str().c_str());
    return result;
};

static int SdxTerm_print(SdxTerm * self, FILE * fp, int flags){
    ostringstream s;

    PrintKey pk = PrintKey(&s, pythonEngine());
    pk(self->t);
    fprintf(fp,"%s",s.str().c_str());
    return 0;
};


static PyMemberDef SdxTerm_members[] = {
    {NULL}  /* Sentinel */
};


static PyMethodDef SdxTerm_methods[] = {
    {"set_type", (PyCFunction)SdxTerm_set_type, METH_VARARGS,
	"Stablish a new type for a variable.",
    },
    {"str", (PyCFunction)SdxTerm_str, METH_VARARGS,
	"Returns a textual representation of the object.",
    },
    {NULL}  /* Sentinel */
};

static PyTypeObject SdxTermType = {
    PyVarObject_HEAD_INIT(NULL, 0)
};

/**
 * Initialization of the module
 */
static void SdxTerm_initModule(PyObject * m){
    SdxTermType.tp_name      = "siadex.SdxTerm";
    SdxTermType.tp_basicsize = sizeof(SdxTerm);
    SdxTermType.tp_dealloc   = (destructor) SdxTerm_dealloc;
    SdxTermType.tp_str       = (reprfunc) SdxTerm_str;
    SdxTermType.tp_flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE;
    SdxTermType.tp_doc       = "Siadex term";
    SdxTermType.tp_methods   = SdxTerm_methods;
    SdxTermType.tp_members   = SdxTerm_members;
    SdxTermType.tp_init      = (initproc) SdxTerm_init;
    SdxTermType.tp_new       = SdxTerm_new;

    if (PyType_Ready(&SdxTermType) < 0)
        return;
    Py_INCREF(&SdxTermType);
    PyModule_AddObject(m, "SdxTerm", (PyObject *) &SdxTermType);
}

#endif
