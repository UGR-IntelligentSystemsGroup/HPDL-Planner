#include "input/papi.hh"
#include "core/planner/state.hh"
#include "core/domain/problem.hh"
#include "core/undo/undoARLiteralState.hh"
#include "core/planner/plan.hh"

UndoARLiteralState::UndoARLiteralState(Engine * e, Literal * l, bool v) 
    : SessionObject(e), UndoElement(e)
{
    added=v;
    ref=l;
    previous=0;
    undone=false;
    time = -1;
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
    // if it was added, remove it from the state
    if(wasAdded()){
	engine->getCurrentPlan()->deleteFromState(ref);
	// if the addition replaced a literal that was already true, that one
	// goes back: the fact did not come from this effect
	if(previous){
	    engine->getCurrentPlan()->addToState(previous);
	    previous=0;
	}
    }
    else 
	engine->getCurrentPlan()->addToState(ref);
    undone=true;
};

// If I add it, I remove it.
// If I remove it, let the one who added it remove it ;)
UndoARLiteralState::~UndoARLiteralState(void) 
{
    if(wasAdded()) {
	if(ref){
	    // after undo() the literal is out of the state (and the one that was
	    // there before has been put back), nothing to remove here
	    if(!undone)
		engine->getCurrentPlan()->deleteFromState(ref);
	    delete ref;
	}
	ref =0;
    }
};

UndoElement * UndoARLiteralState::clone(void) const
{
    UndoARLiteralState * u =
	new UndoARLiteralState(engine, ref->cloneL(),added);
    u->previous=previous;
    u->undone=undone;
    u->time=time;
    return u;
};

