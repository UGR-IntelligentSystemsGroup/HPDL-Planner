#include "core/htn/compoundtask.hh"
#include "core/htn/method.hh"
#include "core/domain/domain.hh"
#include "core/planner/plan.hh"
#include "core/common/constants.hh"
#include "core/lang/textTag.hh"

extern bool PRINTING_PARAMETERS;
extern bool PRINT_NUMBERTYPE;
extern bool PRINT_OBJECTTYPE;
extern bool PRINT_DEFINEDTYPES;

extern bool PRINTING_PARAMETERS;
extern bool PRINT_NUMBERTYPE;
extern bool PRINT_OBJECTTYPE;
extern bool PRINT_DEFINEDTYPES;

template<class T>
struct CloneVM
{
    CloneVM(vector<T *> * v, const CompoundTask * a) {this->v = v;arg = a;};
    void operator()(const T * e)
    {
        v->push_back((T *) e->clone(arg));
    };
    vector<T *> * v;
    const CompoundTask * arg;
};

CompoundTask::CompoundTask(Engine * e, int id, int mid)
    : SessionObject(e), Task(e, id,mid), tpoints(0,0) {
    first = false;
    random = false;
}

CompoundTask::CompoundTask(Engine * e, int id, int mid, const KeyList * v)
    : SessionObject(e), Task(e, id,mid,v), tpoints(0,0) {
    first = false;
    random = false;
}

CompoundTask::CompoundTask(Engine * e, const CompoundTask * other)
    : SessionObject(e), Task(e, other->getId(),other->getMetaId(),other->getParameters()), tpoints(other->tpoints) {
    for_each(other->methods.begin(),other->methods.end(),CloneVM<Method>(&methods,other));
    first = other->first;
    random = other->random;
}

CompoundTask::~CompoundTask(void)
{
    for_each(methods.begin(),methods.end(),Delete<Method>());
};

void CompoundTask::addMethod(Method * m)
{
  methods.push_back(m);
}

void CompoundTask::print(ostream * os, int indent) const
{
	bool PRINT_NUMBERTYPE2, PRINT_OBJECTTYPE2, PRINT_DEFINEDTYPES2;
	string s(indent,' ');

	*os << s << "(:task " << getName() << endl;
	
	PRINTING_PARAMETERS = true;
	
	//Save the old values
	PRINT_NUMBERTYPE2 = PRINT_NUMBERTYPE;
	PRINT_OBJECTTYPE2 = PRINT_OBJECTTYPE;
	PRINT_DEFINEDTYPES2 = PRINT_DEFINEDTYPES;
	
	//Set the new values
	PRINT_NUMBERTYPE = true;
	PRINT_OBJECTTYPE = true;
	PRINT_DEFINEDTYPES = true;
	
	*os << s << "   :parameters (";
	for_each(parameters.begin(),parameters.end(), PrintKey(os, engine));
	*os << ")" << endl;

	//Restore the previous values
	PRINT_OBJECTTYPE = PRINT_OBJECTTYPE2;
	PRINT_DEFINEDTYPES = PRINT_DEFINEDTYPES2;
	PRINT_NUMBERTYPE = PRINT_NUMBERTYPE2;
	
	PRINTING_PARAMETERS = false;

	
	if(isFirst())
		*os << "(!" << endl;
	for_each(methods.begin(),methods.end(),Print<Method>(os,indent + NINDENT));
	*os << s << ")" << endl;
	if(isFirst())
		*os << ")" << endl;

}

void CompoundTask::toxml(XmlWriter * writer, bool complete) const
{
}


void CompoundTask::printHead(ostream * os) const
{
    *os << ":task (" << getName();
    for_each(parameters.begin(),parameters.end(), PrintKey(os, engine));
    * os << ")" << endl;
}

void CompoundTask::prettyPrint(ostream * os) const
{
    // get the string to process
    const Tag * t = engine->getDomain()->metainfo[getMetaId()]->getTag("prettyprint"); 
    if(t == 0){
	printHead(os);
	return;
    }

    string s = ((TextTag *)t)->getValue();

    string var="";
    string output="";
    string::iterator b, e = s.end();
    bool invar=false;
    int v = 0;
    for(b=s.begin();b!=e;b++){
	if(invar) {
	    if(isdigit(*b)){
		var.push_back(*b);
	    }
	    else {
		// substitute with the argument
		v = atoi(var.c_str());
		if(v <= 0 || v > (int) parameters.size())
		    output = output + "$" + var;
		else {
		    output = output + engine->getTermTable()->getTerm(parameters[v - 1])->getName();
		}
		output.push_back(*b);
		invar = false;
	    }
	}
	else if (*b == '$') {
	    invar = true;
	    var = "";
	}
	else {
	    output.push_back(*b);
	}
    }
    // avoid the problem of ending right on a variable.
    if(invar) {
	// substitute with the argument
	v = atoi(var.c_str());
	if(v <= 0 || v > (int) parameters.size())
	    output = output + "$" + var;
	else {
	    output = output + engine->getTermTable()->getTerm(parameters[v - 1])->getName();
	}
    }
    *os << output << endl;
};

Expression * CompoundTask::clone(void) const
{
   return new CompoundTask(engine, this);
}

pkey CompoundTask::getTermId(const char * name) const
{
    pkey result(-1,-1);
    for(methodcit j = methods.begin(); j!= methods.end(); j++)
    {
        result = (*j)->getTermId(name);
        if(result.first != -1)
            return result;
    }
    return result;
}

bool CompoundTask::hasTerm(int id) const
{
    return find_if(methods.begin(),methods.end(),[id](const Method * m){return m->hasTerm(id);}) != methods.end();
}

void CompoundTask::renameVars(Unifier * u, VUndo * undo)
{
    methodcit i, e = methods.end();
    for(i=methods.begin();i!=e;i++)
	(*i)->renameVars(u,undo);
}

bool CompoundTask::isReachable(ostream * err) const
{

    methodcit i, e = methods.end();

    for(i=methods.begin();i!=e; i++){
	if(!(*i)->isReachable(err)) {
	    *err << "In task: " << getName() << " defined near or in: ";
	    *err << "[" << engine->getAPI()->files[engine->getDomain()->metainfo[getMetaId()]->fileid] << "]";
	    *err << ":" << engine->getDomain()->metainfo[getMetaId()]->linenumber << endl;
	    return false;
	}
    }
    return true;
};

bool CompoundTask::provides(const Literal * l) const
{
    if(find_if(methods.begin(),methods.end(),[l](const Method * m){return m->provides(l);}) !=  methods.end())
	return true;
    else
	return false;
};


