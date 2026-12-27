#ifndef TASK_H
#define TASK_H

#include "core/common/constants.hh"
#include <string.h>
#include <stdlib.h>
#include <iostream>
#include "core/common/variablesymbol.hh"
#include "core/common/termTable.hh"
#include "core/common/unifiable.hh"
#include "core/common/expression.hh"
#include "core/common/header.hh"
#include "core/lang/literal.hh"
#include "core/lang/goals/goal.hh"


typedef pair<unsigned int, unsigned int> TPoints;

using namespace std;

class Method;
class CompoundTask;
class TaskHeader;

/**
 * This is the base class for all tasks, whether primitive
 * or abstract.
*/

class Task : public Expression, public Header
{
    public:

        /**
         * @brief Constructor
         * @param name the name of the task
         */
        Task(Engine * e, int id, int mid) : SessionObject(e), Expression(e), Header(e, id,mid) {parent=0; parentMethod=0;parentHeader=0; uni =0; expansionState=0; expansionStateSet=false;};

        Task(Engine * e, int id, int mid, const KeyList * v) : SessionObject(e), Expression(e), Header(e, id,mid,v) {parent=0;parentMethod=0;parentHeader=0;uni=0; expansionState=0; expansionStateSet=false;};

        virtual ~Task(void) {};

        /**
         * @brief Abstract function that defines whether the task is primitive
         */
        inline virtual bool isPrimitiveTask(void) const {return false;};
        /**
         * @brief Abstract function that defines whether the task is compound
         */
        inline virtual bool isCompoundTask(void) const {return false;};;
        /**
         * @brief Abstract function that defines whether the task is a goal
         */
        inline virtual bool isGoalTask(void) const {return false;};
        /**
         * @brief The task is an action description
         */
        inline virtual bool isTaskHeader(void) const {return false;};

        inline virtual bool isDurative(void) const {return false;};

        /**
         * @brief Generates a descriptive string with the content of the task
         * Only prints the headers
         */
        virtual void printHead(ostream * os) const = 0;

        /**
        * We extend the parameters that can be passed to the toxml function.
        * A simpler description (header only) or a complete one can be obtained.
        * @param complete marks whether a detailed description is wanted.
        **/
        virtual void toxml(XmlWriter * writer, bool complete) const = 0;

        virtual void toxml(XmlWriter * writer) const {toxml(writer,true);};

        virtual pkey getTermId(const char * name) const = 0;

        /**
        * Checks whether, once the domain and problem are loaded,
        * there may be some precondition that is unreachable.
        * It is a very simple analysis but it can help to find some
        * errors.
        */
        virtual bool isReachable(ostream * err) const = 0;

        /**
        * Checks whether some action could eventually provide
        * a given literal.
        */
        virtual bool provides(const Literal * l) const = 0;

        /**
        * Returns the task that generated this.
        * null if it does not exist.
        */
        inline CompoundTask * getParent(void) const {return parent;};

        /**
        * Sets the task that generated this.
        */
        inline void setParent(CompoundTask * t) {parent= t;};

        /**
        * Returns the method of the parent task that generated this.
        * null if it does not exist.
        */
        inline Method * getParentMethod(void) const {return parentMethod;};

        /**
        * Sets the method of the parent task that generated this.
        */
        inline void setParentMethod(Method * m) {parentMethod= m;};

        /**
        * Returns the header that this task replaced in the task network.
        * null if it does not exist.
        */
        inline TaskHeader * getParentHeader(void) const {return parentHeader;};

        /**
        * Sets the header that this task replaced in the task network.
        */
        inline void setParentHeader(TaskHeader * h) {parentHeader= h;};

        /**
        * State fingerprint at the moment this task was expanded. Cycle
        * pruning uses it to distinguish infinite recursion (same task,
        * same arguments and same state) from a legitimate repetition in which
        * actions happened in between.
        */
        inline void setExpansionState(unsigned long long h) {expansionState= h; expansionStateSet= true;};

        inline bool hasExpansionState(void) const {return expansionStateSet;};

        inline unsigned long long getExpansionState(void) const {return expansionState;};

        /**
        * Returns the unifier that was used to substitute my variables
        * in case they are fully instantiated
        * null if it does not exist.
        */
        inline Unifier * getUnifier(void) const {return uni;};

        /**
        * Sets the unifier that was used to substitute my variables
        * in case they are fully instantiated
        * null if it does not exist.
        */
        inline void setUnifier(Unifier * u) {uni = u;};

    protected:

        /**
        * Which task generated me, or null if nobody generated me.
        */
        CompoundTask * parent;

        /**
        * The method whose expansion generated me.
        */
        Method * parentMethod;

        /**
        * The TaskHeader that this task replaced in the task network.
        */
        TaskHeader * parentHeader;
        unsigned long long expansionState;
        bool expansionStateSet;

        /**
        * The unifier that was used to substitute my variables.
        */
        Unifier * uni;

};

#endif
