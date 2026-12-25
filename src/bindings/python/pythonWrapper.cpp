#include "core/common/constants.hh"
#include "bindings/python/pythonWrapper.hh"
bool FLAG_TRUSTED=true;
#ifdef PYTHON_FOUND

#include "core/common/termTable.hh"
#include "core/common/header.hh"
#include "core/unify/unifier.hh"
#include "core/unify/unifierTable.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "input/papi.hh"
#include "core/engine/engine.hh"
#include "pyAPI.cpp"

using namespace std;

// Session the siadex types of the embedded interpreter belong to. Python
// callbacks do not receive a context; it is resolved here.
static Engine * python_engine = 0;

Engine * pythonEngine(void)
{
    return python_engine;
}

ostream * PythonWrapper::errOf(void)
{
    return python_engine ? python_engine->err() : &cerr;
}

PythonWrapper::PythonWrapper(void)
    : engine(0)
{
    initInterpreter();
}

PythonWrapper::PythonWrapper(Engine * e)
    : engine(e)
{
    initInterpreter();
}

void PythonWrapper::setEngine(Engine * e)
{
    engine = e;
    python_engine = e;
}

Engine * PythonWrapper::getEngine(void) const
{
    return engine;
}

void PythonWrapper::initInterpreter(void)
{
    python_engine = engine;
    Py_Initialize();

    // In Python 3 the module is created with PyModule_Create and must be registered
    // in sys.modules so that PyImport_ImportModule("siadex") finds it.
    static PyModuleDef SiadexModule = {
        PyModuleDef_HEAD_INIT, "siadex", "API embebida de Siadex", -1,
        SiadexMethods, NULL, NULL, NULL, NULL
    };
    PyObject * sdx = PyModule_Create(&SiadexModule);
    if(sdx)
        PyDict_SetItemString(PyImport_GetModuleDict(), "siadex", sdx);

    // we use the standard one as namespace
    modules.push_back(PyImport_ImportModule("__main__"));
    modules.push_back(PyImport_ImportModule("siadex"));

    if(modules[1] == 0){
        *PythonWrapper::errOf() << "Fatal Error: Python is unable to load module 'siadex'" << endl;
        exit(EXIT_FAILURE);
    }

    SdxTerm_initModule(modules[1]);
    SdxUTable_initModule(modules[1]);
    SdxLiteral_initModule(modules[1]);

    // get the name dictionary associated with the namespace
    pDict = PyModule_GetDict(modules.front());
    if(pDict == 0){
        *PythonWrapper::errOf() << "Fatal Error: Python is unable to find dictionary." << endl;
        exit(EXIT_FAILURE);
    }
};

PythonWrapper::~PythonWrapper(void)
{
    vector<PyObject *>::iterator i, e;
    e = modules.end();
    for(i=modules.begin();i!=e;i++)
        Py_DECREF(*i);
    Py_DECREF(pDict);
    Py_Finalize();
};

void PythonWrapper::loadModule(const char * module)
{
    modules.push_back(PyImport_ImportModule((char *)module));
    if(modules.front() == 0){
        *PythonWrapper::errOf() << "Fatal Error: Python is unable to load module '" << module << "'" << endl;
        exit(EXIT_FAILURE);
    }
    PyObject * dict = PyModule_GetDict(modules.back());
    if(!dict || PyDict_Merge(pDict,dict,0)!=0){
        *PythonWrapper::errOf() << "Fatal Error: Python is unable to load dictionary of module '" << module << "'" << endl;
        exit(EXIT_FAILURE);
    }
    Py_DECREF(dict);
};

PyObject * PythonWrapper::parse(const Header * func, const char * code)
{
    string aux;
    ostringstream mycode;
    const char * ret;
    bool inCad1 = false, inCad2 = false;

    mycode << "def " << func->getName() << "(";
    keylistcit i,b = func->parametersBegin(), e = func->parametersEnd();
    TermTable * termtable = engine ? engine->getTermTable() : 0;
    for(i = b; i != e; i++){
        ret = termtable->getVariable((*i))->getName();
        if(i!=b)
            mycode << ", ";
        mycode << &(ret[1]);
    }
    mycode << "):" << endl;
    aux = code;
    string tmp = "";
    // remove the '?' from the variables
    int j, k = aux.size();
    for(j=0; j != k; j++){
        if(aux[j] == '\n'){
            mycode << "\t" << tmp << endl;
            tmp ="";
        }
        else if(aux [j] == '\"'){
            if(inCad1)
                inCad1 = false;
            else
                inCad1 = true;
            tmp += aux[j];
        }
        else if(aux [j] == '\''){
            if(inCad2)
                inCad2 = false;
            else
                inCad2 = true;
            tmp += aux[j];
        }
        else if(aux[j] != '?' ) {
            tmp += aux[j];
        }
        else if(aux[j] == '?' && (inCad1 || inCad2)){
            tmp += aux[j];
        }
    }

    mycode << endl << endl <<  "RETURN = " << func->getName() << "(";
    int c, max = func->sizep();
    for(c=0; c < max; c++){
        if(c!=0)
            mycode << ", ";
        mycode << "v" << c;
    }
    mycode << ")" << endl;

    PyObject * obj =Py_CompileString(mycode.str().c_str(),func->getName(),Py_file_input);
    if(!obj){
        *PythonWrapper::errOf() << "Error: PythonWrapper::parse(): Unable to parse python : " << endl << mycode.str() << endl;
    }

    return obj;
};

bool PythonWrapper::exec(PyObject * pCode, const Header * func, const Unifier * context, UnifierTable * u, double * res) const
{
    TermTable * termtable = engine->getTermTable();
    ostream * err = PythonWrapper::errOf();
    *res = 0;
    char var[5];

    PyObject * pResult;

    keylistcit i, e = func->parametersEnd();
    int c=0;
    pkey aux;

    if(engine->getCurrentPlan() && engine->getCurrentPlan()->FLAG_VERBOSE){
        *err << "(***) Python call: ";
        *err << "(" << func->getName();
        for(i=func->parametersBegin();i!=e;i++){
            aux = (*i);
            if(context)
                context->getSubstitution((*i).first,&aux);
            *err << " ";
            termtable->print(aux,err);
        }
        *err << ")" << endl;
    }

    // put the arguments in the python dictionary
    for(i=func->parametersBegin(); i!= e; i++,c++){
        snprintf(var,4,"v%d",c);
        aux = (*i);
        if(context)
            context->getSubstitution((*i).first,&aux);
        if(termtable->isNumber(aux)){
            PyObject * n = PyFloat_FromDouble(aux.second);
            PyDict_SetItemString(pDict,var,n);
            Py_DECREF(n);
        }
        else if(termtable->isConstant(aux)){
            PyObject * s = PyUnicode_FromString(termtable->getConstant(aux)->getName());
            PyDict_SetItemString(pDict,var,s);
            Py_DECREF(s);
        }
        else if(u != 0){
            PyObject * l = PyList_New(0);
            PyDict_SetItemString(pDict,var,l);
            Py_DECREF(l);
        }
        else {
            *err << "Error: PythonWrapper::exec(): Passing an unbound variable to a python function: " << aux.first << endl << endl;
            exit(EXIT_FAILURE);
        }
    }

    PyEval_EvalCode(pCode, pDict, pDict);

    pResult = PyDict_GetItemString(pDict,"RETURN");
    if(!pResult){
        if(engine->getCurrentPlan() && engine->getCurrentPlan()->FLAG_VERBOSE)
            *err << "(***) Python call fail!" << endl;
        return false;
    }
    else{
        PyObject * type = PyObject_Type(pResult);
        if(engine->getCurrentPlan() && engine->getCurrentPlan()->FLAG_VERBOSE){
            *err << "(***) Python call result: ";
            PyObject_Print(pResult,stderr,Py_PRINT_RAW);
            *err << " ";
            PyObject_Print(type,stderr,Py_PRINT_RAW);
            *err << endl;
        }
        if(PyFloat_Check(pResult)){
            *res = PyFloat_AsDouble(pResult);
        }
        else if(PyLong_Check(pResult)){
            *res = (double) PyLong_AsLong(pResult);
        }
        else if(PyLong_Check(pResult)){
            *res = (double) PyLong_AsLong(pResult);
        }
        else if(PyBool_Check(pResult)){
            *res = (double) PyLong_AsLong(pResult);
        }
        else{
            *err << "Warning: PythonWrapper::exec(): Unexpected return type" << endl;
        }
        Py_DECREF(type);
        if(u){
            // check whether free variables came in
            c=0;
            for(i=func->parametersBegin(); i!= e; i++,c++){
                aux = (*i);
                snprintf(var,4,"v%d",c);
                if(context)
                    context->getSubstitution((*i).first,&aux);
                if(termtable->isVariable(aux)){
                    // it is a free variable.
                    // We look up whether some value has been assigned to it
                    PyObject * pList = PyDict_GetItemString(pDict,var);
                    int us = u->countUnifiers();
                    if(pList){
                        if(PyList_Check(pList)){
                            int s = PyList_Size(pList);
                            s--;
                            for(int j=0; j<=s; j++){
                                PyObject * item = PyList_GetItem(pList,j);
                                if(!addUnifier(item,u,aux.first,us,j==s))
                                {
                                    u->eraseAll();
                                    return false;
                                }
                            }
                        }
                        else if(!addUnifier(pList,u,aux.first,us,true)){
                            u->eraseAll();
                            return false;
                        }
                    }
                    else {
                        u->eraseAll();
                        return false;
                    }
                }
            }
        }
    }
    return res;
};

bool PythonWrapper::addUnifier(PyObject * pObj, UnifierTable * ut, int v, int size, bool last) const
{
    // this is an internal use method.
    TermTable * termtable = engine->getTermTable();
    Domain * domain = engine->getDomain();
    ostream * err = PythonWrapper::errOf();

    // Check the type of object we want to add to the unification table
    pair<int,double> key(-1,0);

    if(PyFloat_Check(pObj)){
        key.second = PyFloat_AsDouble(pObj);
    }
    else if(PyLong_Check(pObj)){
        key.second = (double) PyLong_AsLong(pObj);
    }
    else if(PyLong_Check(pObj)){
        key.second = (double) PyLong_AsLong(pObj);
    }
    else if(PyBool_Check(pObj)){
        key.second = (double) PyLong_AsLong(pObj);
    }
    else if(PyUnicode_Check(pObj)){
        string s = PyUnicode_AsUTF8(pObj);
        // the constant should have been defined previously, otherwise
        // it is an error
        Domain * domain = engine->getDomain();
        ldictionaryit posit = (domain->cdictionary).find(s.c_str());
        if(posit != (domain->ldictionary).end()) {
            // return the pkey of the constant
            key.first = (*posit).second;
        }
        else {
            ConstantSymbol * n = new ConstantSymbol(engine, s.c_str(),-1);
            key = termtable->addConstant(n);
        }
    }
    else {
        *err << "Warning: PythonWrapper: Unexpected type found!.";
        PyObject_Print(pObj,stderr,Py_PRINT_RAW);
        *err << endl;
        return false;
    }

    // once we have the object, we add it
    // to the existing unifications
    if(!size) {
        // there are no previous unifications
        Unifier * u = new Unifier(engine);
        u->addSubstitution(v,key);
        ut->addUnifier(u);
    }
    unifierit b = ut->getUnifierBegin(), e;
    e = b + size;
    for(b = ut->getUnifierBegin(); b!=e; b++){
        if(last) {
            // this is for efficiency reasons. If I am the last one
            // to be added to the unifier table, then it is not necessary
            // to clone, I can reuse the previous unification to which
            // I add myself
            (*b)->addSubstitution(v,key);
        }
        else {
            // otherwise I must clone the structure before
            // adding myself
            Unifier * u = (*b)->clone();
            u->addSubstitution(v,key);
            ut->addUnifier(u);
        }
    }
    return true;
};

void PythonWrapper::loadFile(const char * name){
    FILE * fp = fopen(name,"r");
    if(fp == 0){
        *PythonWrapper::errOf() << "Errof: PythonWrapper:loadFile. File not found:" << name;
    }
    PyRun_SimpleFile(fp,name);
};

int PythonWrapper::loadStr(const char * code){
    if(code){
        PyObject * src = Py_CompileString(code,"<embedded>",Py_single_input);
        if(src == NULL){
            *PythonWrapper::errOf() << "Error: PythonWrapper::parse(): Unable to parse python : " << endl << code << endl;
            return -1;
        }
        Py_XDECREF (src);
        queue.push_back(code);
    }
    return 0;
};

int PythonWrapper::execQueue(void){
    int s = queue.size();
    for(int i=0; i<s;i++){
        if(PyRun_SimpleString(queue[i].c_str())){
            *PythonWrapper::errOf() << "Error: PythonWrapper::exec(): Unable to execute python : " << endl << queue[i] << endl;
            return -1;
        }
    }
    queue.clear();
    return 0;
};

#endif
