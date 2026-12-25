#ifndef COMPARATIONGOAL_HH
#define COMPARATIONGOAL_HH

#include "core/common/constants.hh"
#include "core/unify/unifierTable.hh"
#include "core/common/termTable.hh"
#include "core/common/evaluable.hh"
#include "core/lang/goals/goal.hh"

using namespace std;

enum Comparator {CEQUAL,CGREATHER,CLESS,CLESS_EQUAL,CGREATHER_EQUAL,CDISTINCT};

struct Compare
{
    bool operator()(Comparator c, const pkey & a, const pkey & b)
    {
        switch(c)
        {
            case CEQUAL: return (a.first == b.first && a.second == b.second); break;
            case CDISTINCT: return (a.first == b.first && a.second != b.second); break;
            case CGREATHER: return (a.first == -1 && b.first == -1 && a.second > b.second); break;
            case CLESS: return (a.first == -1 && b.first == -1 && a.second < b.second); break;
            case CLESS_EQUAL: return (a.first == -1 && b.first == -1 && a.second <= b.second); break;
            case CGREATHER_EQUAL: return (a.first == -1 && b.first == -1 && a.second >= b.second); break;
            default: return false;
        };
    return false;
    };
};

using namespace std;

/**
 * This class performs the comparison between two elements
 * usually numeric.
 */
class ComparationGoal :public Goal
{
  public:
    explicit ComparationGoal(Engine * e = 0);

    virtual bool isComparationGoal(void) {return true;};

    virtual ~ComparationGoal(void);

    /**
     * @brief Creates an exact copy of the object.
     * @description All heirs must implement this method.
     * @author oscar
    */
    virtual Expression * clone(void) const;

    /**
     @brief Prints the content of the object to standard output.
     @param indent the number of spaces to leave before the string.
    */
    virtual void print(ostream * os, int indent) const;

    virtual void toxml(XmlWriter * writer) const;

    /**
     @brief Given a primitive task and a series of unifications, all the
     possible primitive tasks resulting from all the possible unifications are built.
    */
    virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, pair<unsigned int,unsigned int> * protection) const;

    /**
     @brief sets the first element to make the comparison
    */
    virtual void setFirst(Evaluable * f) {assert(f); assert(!first); first = f;};

    /**
     @brief sets the second element to make the comparison
    */
    virtual void setSecond(Evaluable * s) {assert(s); assert(!second); this->second = s;};

    /**
     @brief sets the first element to make the comparison
    */
    virtual const Evaluable *  getFirst(void) const {return first;};

    /**
     @brief sets the second element to make the comparison
    */
    virtual const Evaluable * getSecond(void) const {return second;};

    virtual void setComparator(Comparator c) {comp = c;};

    virtual Comparator getComparator(void) const {return comp;};

    virtual pkey getTermId(const char *) const;

    virtual bool hasTerm(int id) const;

    virtual void renameVars(Unifier * u, VUndo * undo);

    virtual bool isReachable(ostream * err, bool inheritPolarity) const {return true;};

  protected:
    Evaluable * first;
    Evaluable * second;
    Comparator comp;

    const char * printComp(Comparator c) const;
};

#endif
