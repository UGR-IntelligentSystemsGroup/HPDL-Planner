#ifndef TASK_HEADER_H
#define TASK_HEADER_H

#include "core/common/constants.hh"
#include "core/common/constantsymbol.hh"
#include <assert.h>
#include "core/common/term.hh"
#include "core/common/variablesymbol.hh"
#include "core/htn/task.hh"

using namespace std;

class TaskHeader: public Task {
public:
    /**
    @brief Constructor.
    @param name The name of the task.
    */
    TaskHeader(Engine * e, int id, int mid);

    TaskHeader(Engine * e, int id, int mid, const KeyList * v);

    TaskHeader(Engine * e, const TaskHeader * t);

    virtual ~TaskHeader(void) {};

    /**
    * @brief The task is an action description
    */
    inline virtual bool isTaskHeader(void) const {return true;};

    /**
    @brief makes an exact copy of this.
    */
    virtual Expression * clone(void) const;

    /**
    @brief Prints the content of the object.
    @param os An output stream, standard output by default.
    */
    virtual void print(ostream * os, int indent = 0) const;

    virtual void vcprint(ostream * os, int indent = 0) const {
        print(os, indent);
    }
    ;

    virtual void toxml(XmlWriter * writer) const {
        toxml(writer, true);
    }
    ;

    virtual void toxml(XmlWriter * writer, bool complete) const;

    virtual void vctoxml(XmlWriter * w) const {
        toxml(w);
    }
    ;

    /**
    @brief True if the task this header refers to is an inline primitive task
    (the `:inline` of the HPDL frontend or the action the HDDL frontend
    synthesises for an empty method network): it does nothing in the plan.
    */
    bool isInlineTask() const;

    virtual void printHead(ostream * os) const {
        if (isInlineTask()) {
            // the line an inline primitive prints (PrimitiveTask::printHead)
            *os << ":action (:inline)" << endl;
            return;
        }
        *os << ":unexpanded ";
        print(os);
    }
    ;

    virtual pkey getTermId(const char * name) const;

    virtual bool hasTerm(int id) const;

    virtual void renameVars(Unifier * u, VUndo * undo);

    virtual bool isReachable(ostream * err) const {
        return true;
    }
    ;

    virtual bool provides(const Literal * l) const {
        return false;
    }
    ;

};

#endif
