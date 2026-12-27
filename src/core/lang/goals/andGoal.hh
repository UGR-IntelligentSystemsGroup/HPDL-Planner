#ifndef ANDGOAL_HH
#define ANDGOAL_HH

#include "core/common/constants.hh"
#include <vector>
#include "core/lang/containerGoal.hh"
#include "core/unify/unifierTable.hh"
#include "core/common/termTable.hh"

using namespace std;

class AndGoal :public ContainerGoal
{
    public:
	   explicit AndGoal(Engine * e = 0) : SessionObject(e), ContainerGoal(e) {};

	   AndGoal(Engine * e, const AndGoal * ag);

           virtual ~AndGoal(void);
	
           inline goalcit getBegin(void) const {return goals.begin();}; 

           inline goalcit getEnd(void) const {return goals.end();}; 

           inline int size(void) const {return goals.size();};

           virtual void addGoal(const Goal * g) {assert(g!=0); goals.push_back((Goal *) g->clone());};

           virtual void addGoalByRef(Goal * g) {assert(g!=0); goals.push_back(g);};

           virtual bool isAndGoal(void) {return true;};

           /**
            * @brief Makes an exact copy of the object.
            * @description All the inheritors must implement this method.
            * @author oscar
            */
           virtual Expression * clone(void) const;

           /**
             @brief Prints the content of the object to the standard output.
             @param indent the number of spaces to leave before the string.
            */
           virtual void print(ostream * os, int indent=0) const;

           virtual void toxml(XmlWriter * writer) const;

           virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, pair<unsigned int,unsigned int> * protection) const;

           virtual pkey getTermId(const char *) const;

           virtual bool hasTerm(int id) const;

           virtual void renameVars(Unifier * u, VUndo * undo);

	   virtual bool isReachable(ostream * err, bool inheritPolarity) const;

    protected:
        vector<Goal *> goals;
};

#endif
