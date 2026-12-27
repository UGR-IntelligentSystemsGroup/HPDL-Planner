#ifndef FUNCTION_HH
#define FUNCTION_HH

using namespace std;

#include "core/common/constants.hh"
#include <limits.h>
#include "core/lang/effects/literaleffect.hh"

struct EqualPair
{
    const Unifier * u;

    EqualPair(const Unifier * u) {this->u =u;};
    EqualPair(void) {u =0;};

    bool operator()(const pair<int ,float> &pa,const pair<int ,float> &pb) const
    {
    pkey a = pa;
    pkey b = pb;
    if(u)
    {
        if(a.first < -1)
        u->getSubstitution(a.first,&a);
        if(b.first < -1)
        u->getSubstitution(a.first,&b);
    }
    if(a.first == b.first) {
        if(a.first > 0){
        return true;
        }
        else if(a.second == b.second){
        return true;
        }
    }
    return false;
    };
};


/**
 * This class defines the fluent functions stored in the planning
 * state.
 */
class Function: public LiteralEffect
{
  public:
      /**
       * Class constructor.
       * @param id the instance identifier
       * @param mid the metaidentifier
       * @param p The polarity
       * @param val The stored value. 
       */
      Function(Engine * e, int id, int mid, bool p, double val);

      /**
       * Class constructor.
       * @param id the instance identifier
       * @param mid the metaidentifier
       * @param p The polarity
       * @param val The stored value. 
       * @param parameters The parameter list of the fluent.
       */
      Function(Engine * e, int id, int mid, bool p, double val,const KeyList * parameters);

      /**
       * The copy constructor
       * @param c The function to clone
       */
      Function(Engine * e, const Function *c);

      /**
       * Tell whether the object is a function
       * @return always true.
       */
      virtual bool isFunction(void) const {return true;};

      /**
       * Set a new value contained by the function.
       * @param v The value.
       */
      inline void setValue(double v) {value.first=-1; value.second = v;};

      /**
       * Set a new value contained by the function.
       * @param v The value.
       */
      inline void setValue(pkey &nv) {value = nv;};

      /**
       * Returns the value stored in the fluent.
       * @return pkey with the value.
       */
      inline pkey getValue(void) const {return value;};

      /**
       * This function is used by the undo objects
       */
      virtual void setVar(int pos, pkey &newval) {if(pos == -1) value = newval; else setParameter(pos,newval);}

      /**
       * Get a description of the function as a string.
       * @return a pointer to a string
       */
      virtual const char * toString(void) const {static string s; ostringstream os; printL(&os,0); s = os.str(); return s.c_str();}; 

      /**
       * Function inherited from literals, prints a description of the
       * function to an output stream passed as argument.
       * @param os The stream where we will write
       * @param indent a number of spaces left before printing
       */
      virtual void printL(ostream * os, int indent=0) const;

      /**
       * Makes a clone of this class.
       */
      virtual Literal * cloneL(void) const;

      /**
       * Returns the task description in an xml document.
       * @param writer the object to write to.
       **/
      virtual void toxml(XmlWriter * writer) const;

      /**
       * Returns the task description in an xml document.
       * @param writer the object to write to.
       **/
      virtual void toxmlL(XmlWriter * writer) const {toxml(writer);};

      /**
       * Gets the polarity of the function.
       */
      virtual bool getPol(void) const {return true;};

      /**
       * Sets the polarity of the function.
       */
      virtual void setPol(bool t) {};

      virtual void vcprint(ostream * os, int indent=0) const {printL(os,indent);};

  protected:
      // the function, if it is not python, should have an associated value
      pkey value;
};
#endif
