#ifndef AXIOM_H
#define AXIOM_H

#include "core/common/constants.hh"
#include "core/lang/goals/goal.hh"
#include "core/common/header.hh"
#include <vector>

using namespace std;

class Axiom: public Header
{
    public:

    /**
      @brief Constructor
      */
    explicit Axiom(Engine * e = 0) : SessionObject(e), Header(e) {goal=0;code=0;};

    Axiom(Engine * e, int id, int mid) : SessionObject(e), Header(e, id,mid) {goal=0;code=0;};

    Axiom(Engine * e, int id, int mid, const KeyList * v) : SessionObject(e), Header(e, id,mid,v) {goal=0;code=0;};

    Axiom(Engine * e, int id, int mid, const KeyList * v, Goal * g) : SessionObject(e), Header(e, id,mid,v) {goal=g;code=0;};

    /**
     * The copy constructor.
     * /param other. The object to clone
     */
    Axiom(Engine * e, const Axiom * other);

    /**
      @brief Destructor
      */
    virtual ~Axiom(void) {
        if(goal) {delete goal;} 
#ifdef PYTHON_FOUND
        if(code) {Py_DECREF(code);}
#endif
    };

    /**
      @brief Returns the antecedent of the axiom
      */
    inline Goal * getGoal() const {return goal;};

    /**
      @brief Sets the antecedent of the axiom.
      @param g: Goal that we are going to set.
      */
    inline void setGoal(Goal * g) {goal=g;};

    /**
     * @brief makes an exact copy of this.
     */
    virtual Axiom * clone(void) const {return new Axiom(engine, this);};

    /**
      @brief Prints the content of the object.
      @param os An output stream.
      */
    virtual void print(ostream * os, int indent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

    virtual void toxml(ostream * os) const;

    virtual void toxml(XmlWriter * w) const;

    virtual void vctoxml(XmlWriter * w) const {toxml(w);};

        virtual const char * toString(void) const {static string s; ostringstream os; print(&os,0); s = os.str(); return s.c_str();}; 

    /**
     * Given a state and a unification context, verifies whether the
     * axiom is valid.
     * @param state The state against which the axiom will be verified.
     * @param context The unification context.
     * @param pol The polarity, if it is negative a (not axiom) will be assumed
     * @return A non-empty unification table in case of success when evaluating
     * the axiom, null or an empty table otherwise.
     */
    virtual UnifierTable * test(const State * state, const Unifier * context, bool pol, Protection * p);

    /**
     * Returns true if the axiom is encoded in python
     */
    inline bool isPython(void) const {return (code != 0);};

    /**
     * Sets the python code needed to execute the
     * axiom.
     * @param c the code to compile.
     */
    bool setCode(const char * c);

    protected:
    Goal *goal;     /**< @brief Antecedent: Goal that will have to be satisfied for the axiom to be applicable */
    /** python object that stores the code to execute */
    PyObject * code;
};

#endif
