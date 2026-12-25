#include "core/planner/controlrules.hh"
#include <math.h>
#include "core/debug/debugger.hh"
#include "core/domain/domain.hh"
#include "core/undo/undoElement.hh"
#include "core/undo/undoChangeValue.hh"
#include "core/lang/function.hh"
#include "core/lang/effects/fluentEffect.hh"
#include "core/planner/plan.hh"

Controlrules * controlrules;

Controlrules::Controlrules(void) {
	id = 1;
}

Controlrules::~Controlrules(void) {
}


// CONTROL OVER DECISION POINT BT1
int Controlrules::selectPermutableTask(StackNode *context) {
	
	// Get the different options
	int sucount;
	sucount = context->agenda.size();
	
	// Make the selection
	int suselected;
	suselected = context->agenda.at(sucount-1).first;

	
	return suselected;
}

// CONTROL OVER DECISION POINT BT2
int Controlrules::selectTaskExpansion(StackNode *context) {

	// Get the different options
	int ecount;
	ecount = context->offspring->size();
	
	// Make the selection
	int eselected;
	eselected = ecount - 1;
	
	
	return eselected;

}

// CONTROL OVER DECISION POINT BT3
int Controlrules::selectMethod(StackNode *context) {
	
	// Get the different options
	int mcount;
	mcount = context->methods->size();
	
	// Make the selection
	int mselected;
	mselected = 0;
	
	
	return mselected;
}


// CONTROL OVER DECISION POINT BT4
int Controlrules::selectUnification(StackNode *context) {
	
	// Get the different options
	int ucount;
	ucount = context->utable->countUnifiers();
		
	// Make the selection
	int uselected;
	uselected = 0;	
		
	
	return uselected;
}
