 #ifndef CONTROLRULES_HH
#define CONTROLRULES_HH 
 
 #include "core/common/constants.hh"
#include <iostream>
#include <stdlib.h>
#include "core/debug/debugger.hh"
#include "core/common/termTable.hh"
#include "bindings/python/pythonWrapper.hh"
#include <time.h>
#include "input/papi.hh"
#include "core/domain/problem.hh"
#include <stdio.h>
#include <stdlib.h>
#include "core/common/clock.hh"

using namespace std;

class Controlrules
{

	public:
		Controlrules(void);
		~Controlrules();
		
	int selectPermutableTask(StackNode *context);
	
	int selectTaskExpansion(StackNode *context);
	
	int selectMethod(StackNode *context);
	
	int selectUnification(StackNode *context);
	
	int id;
	
};

#endif
