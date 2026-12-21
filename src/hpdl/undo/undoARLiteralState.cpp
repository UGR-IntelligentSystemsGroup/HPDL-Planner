#include "hpdl/parser/papi.hh"
#include "hpdl/planner/state.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/undo/undoARLiteralState.hh"
#include "hpdl/planner/plan.hh"

UndoARLiteralState::UndoARLiteralState(Engine * e, Literal * l, bool v) 
    : SessionObject(e), UndoElement(e)
{
    added=v;
    ref=l;
    time = -1;
    //deleted = false;
    //cerr << l->getPol() << " " << v << endl;
    //l->printL(&cerr);
    //cerr << "---------------------" << endl;
    //assert(l->getPol() == v);
};

void UndoARLiteralState::print(ostream * os) const
{
    if(wasAdded())
	*os << "Added to state: ";
    else
	*os << "Deleted from state: ";
    ref->printL(os,0);
};

void UndoARLiteralState::toxml(XmlWriter * writer) const{
    if(wasAdded()){
	writer->startTag("added");
	if(time== -1 || time >= ATEND)
	    writer->addAttrib("at","end");
	else
	    writer->addAttrib("at",time);
	ref->toxmlL(writer);
	writer->endTag();
    }
    else{
	writer->startTag("deleted");
	if(time== -1 || time >= ATEND)
	    writer->addAttrib("at","end");
	else
	    writer->addAttrib("at",time);
	ref->toxmlL(writer);
	writer->endTag();
    }
};

void UndoARLiteralState::undo(void)
{
    // si fue a�adido eliminar del estado
    if(wasAdded()){
	engine->getCurrentPlan()->deleteFromState(ref);
	//deleted=true;
    }
    else 
	engine->getCurrentPlan()->addToState(ref);
};

// Si yo lo a�ado yo lo quito.
// Si yo lo quito que lo quite el que lo a�adi� ;)
UndoARLiteralState::~UndoARLiteralState(void) 
{
    if(wasAdded()) {
	if(ref){
	    //if(!deleted){
	    //    cerr << "Warning: Destroying a literal not deleted from the state";
	    //    ref->printL(&cerr);
	    //}
	    //cerr << "("<< ref << ")" << " ---@@@@@ ----------------" << endl;
	    //ref->printL(&cerr);
	    //cerr << endl;
	    engine->getCurrentPlan()->deleteFromState(ref);
	    delete ref;
	}
	ref =0;
    }
};

UndoElement * UndoARLiteralState::clone(void) const
{
    return new UndoARLiteralState(engine, ref->cloneL(),added);
};

