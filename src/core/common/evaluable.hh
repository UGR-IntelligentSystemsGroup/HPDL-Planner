#ifndef EVALUABLE_HH
#define EVALUABLE_HH

using namespace std;

#include "core/common/constants.hh"
#include "core/common/termTable.hh"

class State;
class Unifier;

/**
 * This class represents the elements that can be used
 * both in arithmetic and comparison operators.
*/
class Evaluable : public virtual SessionObject
{
    public:
        /**
        * The copy constructor.
        */
        Evaluable(Engine * e, const Evaluable * other) : SessionObject(e) {};
        Evaluable(const Evaluable * other) : SessionObject(other ? other->getEngine() : 0) {};

        /**
        * The default constructor
        */
        explicit Evaluable(Engine * e = 0) : SessionObject(e) {};

        /**
        * The destructor.
        */
        virtual ~Evaluable(void) {};

        /**
        * Operator to clone the class.
        * @return An exact copy of this.
        */
        virtual Evaluable * cloneEvaluable(void) const = 0;

        /**
        * Prints a textual description of the class
        * to an output stream
        * @param os An output stream.
        * @param An indentation (number of blank spaces at the beginning of
        * each line.
        */
        virtual void printEvaluable(ostream * os,int indent=0) const = 0;

        /**
        * Returns the description of the object in an xml document.
        * @param os The stream to write to.
        **/
        virtual void toxmlEvaluable(ostream * os) const{
            XmlWriter * writer = new XmlWriter(os);
            toxmlEvaluable(writer);
            writer->flush();
            delete writer;
        };

        /**
        * Returns the description of the object in an xml document.
        * @param writer the object to write to.
        **/
        virtual void toxmlEvaluable(XmlWriter * writer) const = 0;

        /**
        * Given an identifier, returns the associated key.
        */
        virtual pkey compGetTermId(const char * name) const = 0;

        /**
        * Checks whether the comparator has a term with
        * the identifier passed as argument.
        */
        virtual bool compHasTerm(int id) const = 0;

        /**
        * Performs the renaming of variables.
        */
        virtual void compRenameVars(Unifier * u, VUndo * undo) = 0;

        /**
        * Performs the evaluation of an evaluable object in order to make a
        * comparison or an assignment.
        * On error during the evaluation the first element of the returned
        * pair will have value INT_MAX
        * @param state The current planning state.
        * @param contex The planning context.
        * @return a pkey with the result of the evaluation.
        */
        virtual pkey eval(const State * state, const Unifier * context) const = 0;

        /**
        * Performs the evaluation of an evaluable object in order to make a
        * comparison or an assignment.
        * This evaluation is special to handle time points.
        * On error during the evaluation the first element of the returned
        * pair will have value INT_MAX
        * @param state The current planning state.
        * @param contex The planning context.
        * @param tp This is an output parameter. It will contain a time point if
        * a reference to that element is found during the evaluation.
        * (expects it initialised to (-1,0))
        * @param pol It is an output parameter. If true the tp is not affected
        * by a negative sign, false otherwise. (expects it initialised to true)
        * @return a pkey with the result of the evaluation.
        */
        virtual pkey evaltp(const State * state, const Unifier * context, pkey * tp, bool * pol) const = 0;

        /**
        * Converts the textual description of the object
        * into a string.
        * @return A string with the description of the object.
        */
        virtual const char * toStringEvaluable(void) const {static string s; ostringstream os; printEvaluable(&os,0); s = os.str(); return s.c_str();};

        /**
        * Function to ease the identification of the
        * child classes.
        */
        virtual bool isFluentNumber(void) const {return false;};

        /**
        * Function to ease the identification of the
        * child classes.
        */
        virtual bool isType(const Type *t) const = 0;

        /**
        * Function to ease the identification of the
        * child classes.
        */
        virtual bool isFluentLiteral(void) const {return false;};
};

#endif

