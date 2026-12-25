#include "core/engine/engine.hh"
#include "core/common/constants.hh"
#include "input/papi.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "core/common/termTable.hh"
#include "core/common/parameterContainer.hh"
#include "core/undo/undoElement.hh"
#include "core/htn/compoundtask.hh"
#include "core/htn/primitivetask.hh"
#include "core/htn/tasknetwork.hh"
#include "core/htn/taskheader.hh"
#include "core/lang/goals/goal.hh"
#include "core/lang/effects/effect.hh"
#include <string.h>
#include <stdio.h>
#include <sstream>

using namespace std;

#define NUM_MAX_TASK 100000
#define NUM_MAX_TYPES 100000
#define NUM_MAX_PREDICATES 100000
#define NUM_MAX_AXIOMS 100000
#define DELIM "@"

// Read/write API of the domain loaded in the session. It comes from the
// loose functions of src/core/engine/engineDomain.cpp, which operated on the
// globals domain_interface / termtable; now they are Engine methods.

/**************************************************************
******************* Reading Functions *************************
***************************************************************/

// We return the name of the domain
const char * Engine::getName(void) {

    if (domain->loaded)
        return domain->getName();
    else
        return "";

}

// We return a text string with information about the types, in the form
// "id:type_name"
const char * Engine::getTypes(void) {
    //Returned value
    scratch = "";

    //Iterators
    typetablecit b, e;
    //Temporary variable to store IDs
    char id[NUM_MAX_TYPES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndType();

    // We walk all the tasks
    for(b=domain->getBeginType();b!=e;b++) {
        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

        scratch = scratch + id;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + (*b)->getName() + DELIM + DELIM;

        }

    return scratch.c_str();

}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getRootTypes(void) {
    //Returned value
    scratch = "";

    //Iterators
    typetablecit b, e;
    //Temporary variable to store IDs
    char id[NUM_MAX_TYPES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndType();

    // We walk all the tasks
    for(b=domain->getBeginType();b!=e;b++) {

        if((*b)->isRoot()) {
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + (*b)->getName() + DELIM + DELIM;
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getChildsOfType(int ParentId) {
    bool isChild = false;
    //Returned value
    scratch = "";

    //Iterators
    typetablecit b, e;
    vector< Type * >::const_iterator pb, pe;

    //Temporary variable to store IDs
    char id[NUM_MAX_TYPES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndType();

    // We walk all the tasks
    for(b=domain->getBeginType();b!=e;b++) {

        // We look among all the parents of the type for the sought parent
        isChild = false;
        pe = (*b)->getParentsEnd();
        for(pb=(*b)->getParentsBegin();pb!=pe;pb++) {
            if((*pb)->getId() == ParentId)
                isChild = true;
        }

        if(isChild) {
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + (*b)->getName() + DELIM + DELIM;
        }
    }
    return scratch.c_str();
}

// We return the constants
const char * Engine::getConstants(void) {
    //Returned value
    scratch = "";
    //Iterators
    constablecit b, e;

    //Temporary variable to store IDs
    char id[NUM_MAX_TYPES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = termtable->constants.end();

    // We walk all the tasks
    for(b=termtable->constants.begin();b!=e;b++){
        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));
        scratch = scratch + id;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + DELIM; // Separador
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getTermName(int tid) {
    //Returned value
    scratch = "";

    Term *t = termtable->getTerm(tid);

    scratch = (t)->getName();

    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
bool Engine::isFunction(int pid) {
    bool value = false;

    //Iterators
    literaltablecit b, e;
    keylistcit  pb, pe;

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){

        if(!(*b).second->isFunction()) {
            if((int)(*b).second->getId() == pid) {
                value = true;
            }
        }
    }
    return value;
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getLiteralName(int pid) {
    //Returned value
    scratch = "";

    //Iterators
    literaltablecit b, e;
    keylistcit  pb, pe;

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            scratch = scratch + (*b).second->getName();
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getLiteralArgsList(int pid) {
    bool first;

    //Returned value
    scratch = "";

    //Iterators
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Temporary variable to store IDs
    char id[NUM_MAX_PREDICATES]="";
    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            // We add the arguments of the predicate
            first = true;
            pe = (*b).second->endp();
            for(pb=(*b).second->beginp();pb!=pe;pb++) {
                //TermTable
                Term *  tt = termtable->getTerm(*pb);
                snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(tt)->getId()));
                if(!first)
                    scratch = scratch + DELIM; // Separador
                else
                    first = false;
                scratch = scratch + id;
            }
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getLiterals(void) {
    //Returned value
    scratch = "";

    //Iterators
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Temporary variable to store IDs
    char id[NUM_MAX_PREDICATES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){
        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));
        scratch = scratch + id;
        scratch = scratch + DELIM;
        scratch = scratch + DELIM;
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getPredicates(void) {
    //Returned value
    scratch = "";

    //Iterators
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Temporary variable to store IDs
    char id[NUM_MAX_PREDICATES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){

        if(!(*b).second->isFunction()) {
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador

            // End of the parameters and therefore of this predicate
            scratch = scratch + DELIM;

        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getAxioms(void) {
    //Returned value
    scratch = "";

    //Iterators
    axiomtablecit  b, e;
    //Temporary variable to store IDs
    char id[NUM_MAX_AXIOMS]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndAxiom();

    // We walk all the tasks
    for(b=domain->getBeginAxiom();e!=b;b++){
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_AXIOMS, (double)((int)(*b).second->getId()));
            scratch = scratch + id;
            scratch = scratch + DELIM;
            scratch = scratch + DELIM;
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getAxiomName(int pid) {
    //Returned value
    scratch = "";

    //Iterators
    axiomtablecit b, e;
    keylistcit  pb, pe;

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndAxiom();

    // We walk all the tasks
    for(b=domain->getBeginAxiom();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            scratch = scratch + (*b).second->getName();
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getAxiomArgsList(int pid) {
    bool first;

    //Returned value
    scratch = "";

    //Iterators
    axiomtablecit b, e;
    keylistcit  pb, pe;

    //Temporary variable to store IDs
    char id[NUM_MAX_PREDICATES]="";
    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndAxiom();

    // We walk all the tasks
    for(b=domain->getBeginAxiom();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            // We add the arguments of the predicate
            first = true;
            pe = (*b).second->endp();
            for(pb=(*b).second->beginp();pb!=pe;pb++) {
                //TermTable
                Term *  tt = termtable->getTerm(*pb);
                snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(tt)->getId()));
                if(!first)
                    scratch = scratch + DELIM; // Separador
                else
                    first = false;
                scratch = scratch + id;
            }
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the root types, in the form
// "id:type_name"
const char * Engine::getFunctions(void) {
    //Returned value
    scratch = "";

    //Iterators
    literaltablecit b, e;
    //Temporary variable to store IDs
    char id[NUM_MAX_PREDICATES]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last element
        e = domain->getEndLiteral();

    // We walk all the tasks
    for(b=domain->getBeginLiteral();e!=b;b++){

        if((*b).second->isFunction()) {
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM;
            scratch = scratch + DELIM;
        }
    }
    return scratch.c_str();
}

// We return a text string with information about the tasks, in the form
// "id:meta_id:task_name"
const char * Engine::getTaskName(int tid, int mid) {
    //Returned value
    scratch = "";

    //Iterators
    tasktablecit b, e;

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndTask();

    // We walk all the tasks
    for(b=domain->getBeginTask();b!=e;b++) {

        if ((*b).second->getId() == tid && (*b).second->getMetaId() == mid)
            scratch = scratch + (*b).second->getName();

        }

    return scratch.c_str();

}

// We return a text string with information about the tasks, in the form
// "id:meta_id:task_name"
bool Engine::existsTask(int tid, int mid) {
    //Iterators
    tasktablecit b, e;

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndTask();

    bool value = false;
    // We walk all the tasks
    for(b=domain->getBeginTask();b!=e;b++) {

        if ((*b).second->getId() == tid && (*b).second->getMetaId() == mid)
            value = true;

        }

    return value;

}

// We return a text string with information about the tasks, in the form
// "id:meta_id:task_name"
const char * Engine::getTasksNames(void) {
    //Returned value
    scratch = "";

    //Iterators
    tasktablecit b, e;
    //Temporary variable to store IDs
    char id[NUM_MAX_TASK]="";
    char metaid[NUM_MAX_TASK]="";

    // We wait until the domain is loaded
    while(!domain->loaded);

    // We get the pointer to the last task
    e = domain->getEndTask();

    // We walk all the tasks
    for(b=domain->getBeginTask();b!=e;b++) {
        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_TASK, (double)((int)(*b).second->getId()));
        snprintf(metaid, sizeof metaid, "%.*g", NUM_MAX_TASK, (double)((int)(*b).second->getMetaId()));

        scratch = scratch + id;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + metaid;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + (*b).second->getName() + DELIM + DELIM;

        }

    return scratch.c_str();

}

//We return true if the task is compound and false otherwise
bool Engine::isCompoundTask(int id, int metaid) {

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isCompoundTask())
        return true;
    else
        return false;

}

//Gives the list of preconditions of the method
const char * Engine::getMethodName(int id, int metaid, int m_metaid) {
    //Result
    scratch = "";

    //Iterators
    methodcit b, e;
    tasklistcit tb, te;

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // If it is not a primitive task it has no preconditions
        scratch = "";
    }
    else {
        // We get the compound method
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // We get the pointers to the first and last method to walk them
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) b++;

        // We have found the sought method
        if((*b)->getMetaId() == m_metaid)
            scratch = scratch + (*b)->getName();
    }
        return scratch.c_str();

}

//Gives the list of methods associated to the compound task
const char * Engine::getMethodsFromCompoundTask(int id, int metaid) {
    //Result
    scratch = "";

    //Iterators
    methodcit b, e;

    //Temporary variable to store IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";
    char m_metaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // If it is not a primitive task it has no preconditions
        return "";
    }
    else {

        // We get the compound method
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // We get the pointer to the last method
        e = t->getEndMethod();

        // We walk all the methods
        for(b=t->getBeginMethod();b!=e;b++) {
            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)

            // metaid
            snprintf(t_id, sizeof t_id, "%.*g", NUM_MAX_TASK, (double)(id));
            snprintf(t_metaid, sizeof t_metaid, "%.*g", NUM_MAX_TASK, (double)(metaid));
            snprintf(m_metaid, sizeof m_metaid, "%.*g", NUM_MAX_TASK, (double)((*b)->getMetaId()));

            scratch = scratch + t_id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + t_metaid;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + m_metaid;
            scratch = scratch + DELIM + DELIM; // Separador
        }

        return scratch.c_str();
    }
}

//Gives the list of tasks associated to the method
const char * Engine::getTaskListFromMethod(int id, int metaid, int m_metaid) {
    //Result
    scratch = "";

    //Iterators
    methodcit b, e;
    tasklistcit tb, te;

    //Temporary variable to store IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";

    //Unification vector (it is not used but it is necessary)
    vector<VUndo * > * u = new vector<VUndo*>;

    const Task * t = domain->getTaskMetaID(id, metaid);
    Task * t2;

    if((*t).isPrimitiveTask()) {
        // If it is not a primitive task it has no preconditions
        scratch = "";
    }
    else {
        // We get the compound method
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // We get the pointers to the first and last method to walk them
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) {
            b++;
        }

        // We have found the sought method
        if((*b)->getMetaId() == m_metaid) {

            //We get the associated task network
            TaskNetwork * tn = (*b)->getTaskNetwork();

            // We get the pointer to the last task of the network
            te = tn->getEndTask();
            // We walk all the tasks of the network
            for(tb=tn->getBeginTask();tb!=te;tb++) {
                // We obtain the IDs as a string
                //We convert the id to a string with snprintf (equivalent to gcvt)

                    // We get the header of the task of the task network
                    TaskHeader * th = new TaskHeader(this, (const TaskHeader*) *tb);

                    // We check that it is not an inline
                    if(strcmp(th->getName(),":inline")!=0) {

                        // We unify the header with the domain tasks
                        //to obtain the task the header refers to
                        vector<Task *>* tv = domain->getUnifyTask(th, u);

                        //As it can only refer to one, we take the first task of the
                        //vector of possible unifications returned by the domain unification algorithm
                        t2 = (*tv)[0];

                        //We append the obtained task to the solution in the form 'id:metaid:taskname'
                        snprintf(t_id, sizeof t_id, "%.*g", NUM_MAX_TASK, (double)((int)(*t2).getId()));
                        snprintf(t_metaid, sizeof t_metaid, "%.*g", NUM_MAX_TASK, (double)((int)(*t2).getMetaId()));
                        scratch = scratch + t_id;
                        scratch = scratch + DELIM; // Separador
                        scratch = scratch + t_metaid;
                        scratch = scratch + DELIM + DELIM; // Separador
                    }
            }

        }
        else{
            scratch = "";
        }

    }
        return scratch.c_str();
}

//Gives the list of preconditions of the primitive task
const char * Engine::getPreconditionsFromTask(int id, int metaid) {
    //Result
    scratch = "";

    //Temporary variable to store IDs
    char cid[NUM_MAX_TASK]="";
    char cmetaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if(!(*t).isPrimitiveTask()) {
        // If it is a primitive task it has no associated methods
        return "";
    }
    else {

        // We get the compound method
        PrimitiveTask * t = (PrimitiveTask *) domain->getTaskMetaID(id, metaid);

        Goal * g = t->getPrecondition();

        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(cid, sizeof cid, "%.*g", NUM_MAX_TASK, (double)(id));
        snprintf(cmetaid, sizeof cmetaid, "%.*g", NUM_MAX_TASK, (double)(metaid));

        scratch = scratch + cid;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + cmetaid;
        scratch = scratch + DELIM; // Separador

        if(g!=NULL)
            scratch = scratch + g->toString() + DELIM + DELIM;
        else
            scratch = scratch + "sin_precondiciones" + DELIM + DELIM;

        return scratch.c_str();

    }

}

//Gives the list of effects of the primitive task
const char * Engine::getEffectsFromTask(int id, int metaid) {
    //Result
    scratch = "";

    //Temporary variable to store IDs
    char cid[NUM_MAX_TASK]="";
    char cmetaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if(!(*t).isPrimitiveTask()) {
        // If it is a primitive task it has no associated methods
        return "";
    }
    else {

        // We get the compound method
        PrimitiveTask * t = (PrimitiveTask *) domain->getTaskMetaID(id, metaid);

        const Effect * e = t->getEffect();

        // We obtain the IDs as a string
        //We convert the id to a string with snprintf (equivalent to gcvt)
        snprintf(cid, sizeof cid, "%.*g", NUM_MAX_TASK, (double)(id));
        snprintf(cmetaid, sizeof cmetaid, "%.*g", NUM_MAX_TASK, (double)(metaid));

        scratch = scratch + cid;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + cmetaid;
        scratch = scratch + DELIM; // Separador

        if(e!=NULL)
            scratch = scratch + e->toString() + DELIM + DELIM;
        else
            scratch = scratch + "sin_efectos" + DELIM + DELIM;

        return scratch.c_str();

    }

}

//Gives the list of preconditions of the method
const char * Engine::getPreconditionsFromMethod(int id, int metaid, int m_metaid) {
    //Result
    scratch = "";

    //Iterators
    methodcit b, e;
    tasklistcit tb, te;

    //Temporary variable to store IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";
    char mm_metaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // If it is not a primitive task it has no preconditions
        scratch = "";
    }
    else {
        // We get the compound method
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // We get the pointers to the first and last method to walk them
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) {
            b++;
        }

        // We have found the sought method
        if((*b)->getMetaId() == m_metaid) {

            Goal * g = (*b)->getPrecondition();

            // We obtain the IDs as a string
            //We convert the id to a string with snprintf (equivalent to gcvt)
            snprintf(t_id, sizeof t_id, "%.*g", NUM_MAX_TASK, (double)(id));
            snprintf(t_metaid, sizeof t_metaid, "%.*g", NUM_MAX_TASK, (double)(metaid));
            snprintf(mm_metaid, sizeof mm_metaid, "%.*g", NUM_MAX_TASK, (double)(m_metaid));

            scratch = scratch + t_id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + t_metaid;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + mm_metaid;
            scratch = scratch + DELIM; // Separador

            if(g!=NULL)
                scratch = scratch + g->toString() + DELIM + DELIM;
            else
                scratch = scratch + "sin_precondiciones" + DELIM + DELIM;
        }
        else{
            scratch = "";
        }

    }
        return scratch.c_str();

}

//Gives the number of parameters of a primitive task
int Engine::getNumOfParameters(int id, int metaid) {
    keylistcit e, b;
    //Result
    int num = 0;

    const Task * t = domain->getTaskMetaID(id, metaid);

    e = t->parametersEnd();
    for(b=t->parametersBegin();b!=e;b++)
        num++;

    return num;

}

//Gives the number of parameters of a primitive task
const char * Engine::getParameter(int id, int metaid, int index) {
    //Result
    scratch = "";

    //Parameter
    pkey p;

    //Term
    Term *te;

    if(getNumOfParameters(id, metaid)>index) {

        const Task * t = domain->getTaskMetaID(id, metaid);

        p = t->getParameter(index);

        te = termtable->getTerm((const pkey) p);

        scratch = scratch + te->getName();

    }

    return scratch.c_str();

}

/**************************************************************
******************* Writing Functions *************************
***************************************************************/

// We return the name of the domain
void Engine::setTaskName(int id, int metaid, const char *n) {

    tasktablecit tb, te;
    tasklistcit tnb, tne;
    methodcit mb, me;

    if (domain->loaded) {

        // WE CHANGE THE NAME OF THE HEADERS THAT POINT TO THE TASK

        te = domain->getEndTask();
        // We walk all the tasks of the domain
        for(tb=domain->getBeginTask();te!=tb;tb++) {

            Task * t = (Task *) domain->getTask(tb);

            // If it is compound we walk its methods
            if((*t).isCompoundTask()) {

                CompoundTask *ct = (CompoundTask *) t;

                // We get the pointers to the first and last method to walk them
                me = ct->getEndMethod();

                // We walk all the methods of the compound task
                for(mb=ct->getBeginMethod();me!=mb;mb++) {

                    //We get the associated task network
                    TaskNetwork * tn = (*mb)->getTaskNetwork();

                    // We get the pointer to the last task of the network
                    tne = tn->getEndTask();
                    // We walk all the tasks of the network
                    for(tnb=tn->getBeginTask();tnb!=tne;tnb++) {
                            // We get the header of the task of the task network
                            TaskHeader * th = new TaskHeader(this, (const TaskHeader*) *tnb);
                            // We check that it comes from the same task whose name we are editing
                            // and if so we change the name
                            if(th->getId() == id) {
                                (*th).setName(n);
                            }
                    }

                }

            }

        }

        // WE CHANGE THE NAME OF THE TASK
        Task * t = (Task *) domain->getTaskMetaID(id, metaid);
        (*t).setName(n);

    }

}

/**************************************************************
******************* Misc Functions  ***************************
***************************************************************/

const char * Engine::printDomain(void) {
    //Returned value
    scratch = "";
    //Iterators
    tasktablecit b, e;

    // We get the pointer to the last task
    e = domain->getEndTask();

    //We walk all the tasks, first looking for the compound ones and then for the primitive ones
    scratch = "Tareas Compuestas:\n";

    for(b=domain->getBeginTask();b!=e;b++) {
        if((*b).second->isCompoundTask())
            scratch = scratch + (*b).second->getName() + "\n";
    }

    scratch = scratch + "\nTareas Simples:\n";
    for(b=domain->getBeginTask();b!=e;b++) {
        if((*b).second->isPrimitiveTask())
            scratch = scratch + (*b).second->getName() + "\n";
    }

    return scratch.c_str();

}

const char * Engine::domainToPDDL(int ind) {
    scratch = "";
    domain->print(&pddl_out, ind);
    scratch = pddl_out.str();
    printf("%s\nFIN", scratch.c_str());
    return scratch.c_str();
}

const char * Engine::domainWarnings() {
    return "Not Implemented";

}
