#ifndef DEBUGGER_HH
#define DEBUGGER_HH 

#include "core/common/constants.hh"
#include <string>
#include <iostream>
#include <unordered_map>
#include <ctype.h>
#include "input/hpdl/MyLexer.hh"
#include "core/common/constants.hh"
#include "core/common/displayElement.hh"
#include "core/planner/state.hh"
#include "core/htn/tasknetwork.hh"
#include "core/lang/goals/literalgoal.hh"
#include "core/planner/stacknode.hh"
#include "core/planner/causalTable.hh"
#include "core/planner/selector.hh"
#include "core/planner/plan.hh"

class Engine;


typedef std::unordered_map<std::string, std::string , icaseDJBHash, ieqstr> Dictionary;

using namespace std;



class Debugger: public Selector, public SessionObject
{
    public:
        explicit Debugger(Engine * e = 0); 
        ~Debugger();

        /**
          @brief Prints an error message.
          @param msg  The error message
          @return */
        void printError(const char* msg);

        int prompt(Plan * p);

        void printState(void) const;

        void printAgenda(void) const;

        void printPlan(void) const;

        void printTermtable(void) const;

	/**
	 * Prints all the things in the state
	 * that unify with the literal given as argument.
	 * @param lg The literal to search for
	 */
        void printLiteral(const LiteralGoal * lg) const;

	/**
	 * Prints the content of the display.
	 */
        void printSymbol(const DisplayElement * de) const;

        void printOptions(void) const;

	void printPredicates(void) const;

	void printTasks(void) const;

        void displaySymbol(DisplayElement * exp);

        void describeSymbol(DisplayElement * exp);

        void describeSymbol(const char * exp);

        void printDisplays(void) const;

        void undisplay(int);

        void display(int index);

        void printBreakpoints(void) const;

        void printBreakpoint(int index) const;

        void select(int option);

	void init(void);

        Dictionary dictionary;

        void plotPlan(void);

        void plotCausal(void);

	/**
	 * Sets a breakpoint where the debugger must stop.
	 */
	void setBreakpoint(DisplayElement * exp);

	/**
	 * Re-enables a previously disabled breakpoint. 
	 */
	void enableBreakpoint(int index);

	/**
	 * Disables a previously enabled breakpoint. 
	 */
	void disableBreakpoint(int index);

	/**
	 * Tests whether a breakpoint has been triggered.
	 */
	bool testBreakpoints(Stage s, const StackNode * n);

	void eval(const Goal * g) const;

	void apply(Effect * e) const;

	virtual int selectFromAgenda(Plan * p);

	virtual int selectTask(Plan * p);

	virtual int selectMethod(Plan * p);

	virtual int selectUnification(Plan * p);

	void setFReadLine(char * (* fptr) (const char *)){read_line = fptr;};

	/**
	 * Sets the list of options that the user can select from the console.
	 */
	inline void setOptions(const vector<string> * tmp) {options = tmp;};
	// ---------------------------------------
	// Internal use variables, do not touch.
	// ---------------------------------------
        // flag to make the debugger stop and continue
        // the execution
        bool cont;

        // flag to check whether the next command was executed
        bool next;
	
        // flag to check whether the nextexp command was executed
        bool nexp;

        string tmpdir;

        string viewerCommand;

        string dotPath; 

        int option;

    private:
        /*
            Management of the user input
        */
        istream * preprocessLine(void);

        vector<DisplayElement *> displayList;
        vector<DisplayElement *> breakpointList;
        vector<bool> enabledDisplays;
        vector<bool> enabledBreakpoints;

	/** Holds the list of current options */
	const vector<string> * options;

	/**
	 * A local copy of the plan.
	 */
	Plan * plan;

	/**
	 * This function pointer is used by the debugger to capture a command,
	 * from the command line or from anywhere else. The function receives as
	 * arguments the prompt, and expects to receive a string with the command written.
	 **/
	char * (* read_line) (const char *);
};

#endif
