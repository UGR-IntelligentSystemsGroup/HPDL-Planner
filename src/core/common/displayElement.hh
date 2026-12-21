#ifndef DISPLAYELEMENT
#define DISPLAYELEMENT

#include <vector>
#include "core/common/term.hh"
#include "core/common/termTable.hh"
#include "input/papi.hh"
#include "core/lang/goals/goal.hh"

using namespace std;

class DisplayElement
{
    public:
        string name;
        bool pol;
        Goal * goal;

        DisplayElement(void)
        {
            name = "";
            pol = true;
            goal = 0;
        };

        ~DisplayElement(void)
        {
	    if(goal)
		delete goal;
        };

        void print(ostream * os) const
        {
            if(goal){
		goal->print(os,0);
            }
            else
                *os << name;

        };
};
#endif
