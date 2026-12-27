#ifndef LITERALGOAL_HH
#define LITERALGOAL_HH

#include "core/common/constants.hh"
#include <assert.h>
#include "core/lang/goals/goal.hh"
#include "core/unify/unifierTable.hh"
#include "core/common/header.hh"
#include <unordered_map>

using namespace std;

class State;

class LiteralGoal : public Goal, public Literal 
{
    public:

        /**
          @brief Constructor.
          @param n name of the literal.
          @param p The polarity, positive by default.
         */
        LiteralGoal(Engine * e, int id, int mid,  bool p=true);

        LiteralGoal(Engine * e, int id, int mid, const KeyList * param, bool p=true);

	LiteralGoal(Engine * e, const LiteralGoal * other);

        virtual ~LiteralGoal(void) {};

        virtual bool isLiteral(void) const {return true;};

        /**
        * @brief makes an exact copy to this.
        */
        virtual Expression * clone(void) const;

        virtual Literal * cloneL(void) const {return (Literal *) clone();};

        /**
        @brief Prints the content of the object.
        @param os An output stream.
        */
        virtual void print(ostream * os, int indent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

        virtual void toxmlL(XmlWriter * writer) const {toxml(writer);};;

        virtual void toxml(XmlWriter * writer) const;

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

        /**
          @brief Given a state, all the possible unifications of this literal with the state are computed.
          @param context, substitutions made previously, it can be left as null. For example in the case
          of (and (l1 ?x ?y) (l2 ?x ?w)), the possible substitution of ?x made during the unification of l1 must be taken
          into account for the unification of l2.
          @return The result is returned in a table of unifiers.
         */
        virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, pair<unsigned int,unsigned int> * protection) const;

        virtual pkey getTermId(const char * name) const;

        virtual bool hasTerm(int id) const;

        virtual void renameVars(Unifier * u, VUndo * undo);

	virtual bool isReachable(ostream * err, bool pol) const;

        virtual void printL(ostream * os, int indent=0) const {print(os,indent);};

	virtual bool getPol(void) const {return getPolarity();};

	virtual void setPol(bool t) {setPolarity(t);};

};

typedef std::unordered_multimap<int, Literal *> ISTable;
typedef ISTable::const_iterator iscit;
typedef ISTable::iterator isit;

#endif
