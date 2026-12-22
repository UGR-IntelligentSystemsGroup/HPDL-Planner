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

// API de lectura/escritura del dominio cargado en la sesion. Procede de las
// funciones sueltas de src/core/engine/engineDomain.cpp, que operaban sobre las
// globales domain_interface / termtable; ahora son metodos de Engine.

/**************************************************************
******************* Funciones de Lectura **********************
***************************************************************/

// Devolvemos el nombre del dominio
const char * Engine::getName(void) {

    if (domain->loaded)
        return domain->getName();
    else
        return "";

}

// Devolvemos una cadena de texto con informacion de los tipos, de la forma
// "id:nombre_tipo"
const char * Engine::getTypes(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    typetablecit b, e;
    //Variable temporal para guardar IDs
    char id[NUM_MAX_TYPES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndType();

    // Recorremos todas las tareas
    for(b=domain->getBeginType();b!=e;b++) {
        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

        scratch = scratch + id;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + (*b)->getName() + DELIM + DELIM;

        }

    return scratch.c_str();

}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getRootTypes(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    typetablecit b, e;
    //Variable temporal para guardar IDs
    char id[NUM_MAX_TYPES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndType();

    // Recorremos todas las tareas
    for(b=domain->getBeginType();b!=e;b++) {

        if((*b)->isRoot()) {
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + (*b)->getName() + DELIM + DELIM;
        }
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getChildsOfType(int ParentId) {
    bool isChild = false;
    //Valor devuelto
    scratch = "";

    //Iteradores
    typetablecit b, e;
    vector< Type * >::const_iterator pb, pe;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_TYPES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndType();

    // Recorremos todas las tareas
    for(b=domain->getBeginType();b!=e;b++) {

        // Buscamos entre todos los padres del tipo si esta el padre buscado
        isChild = false;
        pe = (*b)->getParentsEnd();
        for(pb=(*b)->getParentsBegin();pb!=pe;pb++) {
            if((*pb)->getId() == ParentId)
                isChild = true;
        }

        if(isChild) {
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador
            scratch = scratch + (*b)->getName() + DELIM + DELIM;
        }
    }
    return scratch.c_str();
}

// Devolvemos las constantes
const char * Engine::getConstants(void) {
    //Valor devuelto
    scratch = "";
    //Iteradores
    constablecit b, e;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_TYPES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = termtable->constants.end();

    // Recorremos todas las tareas
    for(b=termtable->constants.begin();b!=e;b++){
        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_TYPES, (double)((int)(*b)->getId()));
        scratch = scratch + id;
        scratch = scratch + DELIM; // Separador
        scratch = scratch + DELIM; // Separador
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getTermName(int tid) {
    //Valor devuelto
    scratch = "";

    Term *t = termtable->getTerm(tid);

    scratch = (t)->getName();

    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
bool Engine::isFunction(int pid) {
    bool value = false;

    //Iteradores
    literaltablecit b, e;
    keylistcit  pb, pe;

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){

        if(!(*b).second->isFunction()) {
            if((int)(*b).second->getId() == pid) {
                value = true;
            }
        }
    }
    return value;
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getLiteralName(int pid) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    literaltablecit b, e;
    keylistcit  pb, pe;

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            scratch = scratch + (*b).second->getName();
        }
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getLiteralArgsList(int pid) {
    bool first;

    //Valor devuelto
    scratch = "";

    //Iteradores
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_PREDICATES]="";
    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            // Agregamos los argumentos del predicado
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

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getLiterals(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_PREDICATES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){
        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
        snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));
        scratch = scratch + id;
        scratch = scratch + DELIM;
        scratch = scratch + DELIM;
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getPredicates(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    literaltablecit b, e;
    keylistcit  pb, pe;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_PREDICATES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){

        if(!(*b).second->isFunction()) {
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM; // Separador

            // Fin de los parametros y por consiguiente de este predicado
            scratch = scratch + DELIM;

        }
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getAxioms(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    axiomtablecit  b, e;
    //Variable temporal para guardar IDs
    char id[NUM_MAX_AXIOMS]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndAxiom();

    // Recorremos todas las tareas
    for(b=domain->getBeginAxiom();e!=b;b++){
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_AXIOMS, (double)((int)(*b).second->getId()));
            scratch = scratch + id;
            scratch = scratch + DELIM;
            scratch = scratch + DELIM;
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getAxiomName(int pid) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    axiomtablecit b, e;
    keylistcit  pb, pe;

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndAxiom();

    // Recorremos todas las tareas
    for(b=domain->getBeginAxiom();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            scratch = scratch + (*b).second->getName();
        }
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getAxiomArgsList(int pid) {
    bool first;

    //Valor devuelto
    scratch = "";

    //Iteradores
    axiomtablecit b, e;
    keylistcit  pb, pe;

    //Variable temporal para guardar IDs
    char id[NUM_MAX_PREDICATES]="";
    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndAxiom();

    // Recorremos todas las tareas
    for(b=domain->getBeginAxiom();e!=b;b++){
        if((int)(*b).second->getId() == pid) {
            // Agregamos los argumentos del predicado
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

// Devolvemos una cadena de texto con informacion de los tipos raiz, de la forma
// "id:nombre_tipo"
const char * Engine::getFunctions(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    literaltablecit b, e;
    //Variable temporal para guardar IDs
    char id[NUM_MAX_PREDICATES]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador al ultimo elemento
        e = domain->getEndLiteral();

    // Recorremos todas las tareas
    for(b=domain->getBeginLiteral();e!=b;b++){

        if((*b).second->isFunction()) {
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
            snprintf(id, sizeof id, "%.*g", NUM_MAX_PREDICATES, (double)((int)(*b).second->getId()));

            scratch = scratch + id;
            scratch = scratch + DELIM;
            scratch = scratch + DELIM;
        }
    }
    return scratch.c_str();
}

// Devolvemos una cadena de texto con informacion de las tareas, de la forma
// "id:meta_id:nombre_tarea"
const char * Engine::getTaskName(int tid, int mid) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    tasktablecit b, e;

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndTask();

    // Recorremos todas las tareas
    for(b=domain->getBeginTask();b!=e;b++) {

        if ((*b).second->getId() == tid && (*b).second->getMetaId() == mid)
            scratch = scratch + (*b).second->getName();

        }

    return scratch.c_str();

}

// Devolvemos una cadena de texto con informacion de las tareas, de la forma
// "id:meta_id:nombre_tarea"
bool Engine::existsTask(int tid, int mid) {
    //Iteradores
    tasktablecit b, e;

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndTask();

    bool value = false;
    // Recorremos todas las tareas
    for(b=domain->getBeginTask();b!=e;b++) {

        if ((*b).second->getId() == tid && (*b).second->getMetaId() == mid)
            value = true;

        }

    return value;

}

// Devolvemos una cadena de texto con informacion de las tareas, de la forma
// "id:meta_id:nombre_tarea"
const char * Engine::getTasksNames(void) {
    //Valor devuelto
    scratch = "";

    //Iteradores
    tasktablecit b, e;
    //Variable temporal para guardar IDs
    char id[NUM_MAX_TASK]="";
    char metaid[NUM_MAX_TASK]="";

    // Esperamos a que el dominio este cargado
    while(!domain->loaded);

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndTask();

    // Recorremos todas las tareas
    for(b=domain->getBeginTask();b!=e;b++) {
        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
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

//Devolvemos verdadero si la tarea es compuesta y false en caso contrario
bool Engine::isCompoundTask(int id, int metaid) {

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isCompoundTask())
        return true;
    else
        return false;

}

//Nos da la lista de precondiciones del metodo
const char * Engine::getMethodName(int id, int metaid, int m_metaid) {
    //Resultado
    scratch = "";

    //Iteradores
    methodcit b, e;
    tasklistcit tb, te;

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // Si no es una tarea primitiva no tiene precondiciones
        scratch = "";
    }
    else {
        // Obtenemos el metodo compuesto
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // Obtenemos los apuntadores al primer y al ultimo metodo para recorrerlos
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) b++;

        // Hemos encontrado el m\u00e9todo buscado
        if((*b)->getMetaId() == m_metaid)
            scratch = scratch + (*b)->getName();
    }
        return scratch.c_str();

}

//Nos devuelve la lista de metodos asociados a la tarea compuesta
const char * Engine::getMethodsFromCompoundTask(int id, int metaid) {
    //Resultado
    scratch = "";

    //Iteradores
    methodcit b, e;

    //Variable temporal para guardar IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";
    char m_metaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // Si no es una tarea primitiva no tiene precondiciones
        return "";
    }
    else {

        // Obtenemos el metodo compuesto
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // Obtenemos el apuntador al ultimo methodo
        e = t->getEndMethod();

        // Recorremos todos los metodos
        for(b=t->getBeginMethod();b!=e;b++) {
            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)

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

//Nos devuelve la lista de tareas asociada al metodo
const char * Engine::getTaskListFromMethod(int id, int metaid, int m_metaid) {
    //Resultado
    scratch = "";

    //Iteradores
    methodcit b, e;
    tasklistcit tb, te;

    //Variable temporal para guardar IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";

    //Vector unificaciones (no se usa pero es necesario)
    vector<VUndo * > * u = new vector<VUndo*>;

    const Task * t = domain->getTaskMetaID(id, metaid);
    Task * t2;

    if((*t).isPrimitiveTask()) {
        // Si no es una tarea primitiva no tiene precondiciones
        scratch = "";
    }
    else {
        // Obtenemos el metodo compuesto
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // Obtenemos los apuntadores al primer y al ultimo metodo para recorrerlos
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) {
            b++;
        }

        // Hemos encontrado el metodo buscado
        if((*b)->getMetaId() == m_metaid) {

            //Obtenemos la red de tareas asociadas
            TaskNetwork * tn = (*b)->getTaskNetwork();

            // Obtenemos el apuntador a la ultima tarea de la red
            te = tn->getEndTask();
            // Recorremos todas las tareas de la red
            for(tb=tn->getBeginTask();tb!=te;tb++) {
                // Obtenemos los IDs en forma de string
                //Convertimos el id a cadena con snprintf (equivalente a gcvt)

                    // Obtenemos la cabecera de la tarea de la red de tareas
                    TaskHeader * th = new TaskHeader(this, (const TaskHeader*) *tb);

                    // Comprobamos que no sea un inline
                    if(strcmp(th->getName(),":inline")!=0) {

                        // Hacemos una unificacion de la cabecera con las tareas del dominio
                        //para obtener la tarea a la que refiere la cabecera
                        vector<Task *>* tv = domain->getUnifyTask(th, u);

                        //Como solo puede referir a una obtenemos la primera tarea del
                        //vector de unificaciones posibles devuelto por el algoritmo de unificacion del dominio
                        t2 = (*tv)[0];

                        //Concatenamos a la solucion la tarea obtenida de la forma 'id:metaid:nombretarea'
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

//Nos da la lista de precondiciones de la tarea primitiva
const char * Engine::getPreconditionsFromTask(int id, int metaid) {
    //Resultado
    scratch = "";

    //Variable temporal para guardar IDs
    char cid[NUM_MAX_TASK]="";
    char cmetaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if(!(*t).isPrimitiveTask()) {
        // Si es una tarea primitiva no tiene metodos asociados
        return "";
    }
    else {

        // Obtenemos el metodo compuesto
        PrimitiveTask * t = (PrimitiveTask *) domain->getTaskMetaID(id, metaid);

        Goal * g = t->getPrecondition();

        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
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

//Nos da la lista de efectos de la tarea primitiva
const char * Engine::getEffectsFromTask(int id, int metaid) {
    //Resultado
    scratch = "";

    //Variable temporal para guardar IDs
    char cid[NUM_MAX_TASK]="";
    char cmetaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if(!(*t).isPrimitiveTask()) {
        // Si es una tarea primitiva no tiene metodos asociados
        return "";
    }
    else {

        // Obtenemos el metodo compuesto
        PrimitiveTask * t = (PrimitiveTask *) domain->getTaskMetaID(id, metaid);

        const Effect * e = t->getEffect();

        // Obtenemos los IDs en forma de string
        //Convertimos el id a cadena con snprintf (equivalente a gcvt)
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

//Nos da la lista de precondiciones del metodo
const char * Engine::getPreconditionsFromMethod(int id, int metaid, int m_metaid) {
    //Resultado
    scratch = "";

    //Iteradores
    methodcit b, e;
    tasklistcit tb, te;

    //Variable temporal para guardar IDs
    char t_id[NUM_MAX_TASK]="";
    char t_metaid[NUM_MAX_TASK]="";
    char mm_metaid[NUM_MAX_TASK]="";

    const Task * t = domain->getTaskMetaID(id, metaid);

    if((*t).isPrimitiveTask()) {
        // Si no es una tarea primitiva no tiene precondiciones
        scratch = "";
    }
    else {
        // Obtenemos el metodo compuesto
        const CompoundTask * t = (const CompoundTask *) domain->getTaskMetaID(id, metaid);

        // Obtenemos los apuntadores al primer y al ultimo metodo para recorrerlos
        b=t->getBeginMethod();
        e = t->getEndMethod();

        while((*b)->getMetaId() != m_metaid && b!=e) {
            b++;
        }

        // Hemos encontrado el metodo buscado
        if((*b)->getMetaId() == m_metaid) {

            Goal * g = (*b)->getPrecondition();

            // Obtenemos los IDs en forma de string
            //Convertimos el id a cadena con snprintf (equivalente a gcvt)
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

//Nos da la el n\u00famero de parametros de una tarea primtiiva
int Engine::getNumOfParameters(int id, int metaid) {
    keylistcit e, b;
    //Resultado
    int num = 0;

    const Task * t = domain->getTaskMetaID(id, metaid);

    e = t->parametersEnd();
    for(b=t->parametersBegin();b!=e;b++)
        num++;

    return num;

}

//Nos da la el n\u00famero de parametros de una tarea primtiiva
const char * Engine::getParameter(int id, int metaid, int index) {
    //Resultado
    scratch = "";

    //Parametro
    pkey p;

    //Termino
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
******************* Funciones de Escritura ********************
***************************************************************/

// Devolvemos el nombre del dominio
void Engine::setTaskName(int id, int metaid, const char *n) {

    tasktablecit tb, te;
    tasklistcit tnb, tne;
    methodcit mb, me;

    if (domain->loaded) {

        // CAMBIAMOS EL NOMBRE DE LAS CABECERAS QUE APUNTAN A LA TAREA

        te = domain->getEndTask();
        // Recorremos todas las tareas del dominio
        for(tb=domain->getBeginTask();te!=tb;tb++) {

            Task * t = (Task *) domain->getTask(tb);

            // Si es compuesta recorremos sus metodos
            if((*t).isCompoundTask()) {

                CompoundTask *ct = (CompoundTask *) t;

                // Obtenemos los apuntadores al primer y al ultimo metodo para recorrerlos
                me = ct->getEndMethod();

                // Recorremos todos los metodos de la tarea compuesta
                for(mb=ct->getBeginMethod();me!=mb;mb++) {

                    //Obtenemos la red de tareas asociadas
                    TaskNetwork * tn = (*mb)->getTaskNetwork();

                    // Obtenemos el apuntador a la ultima tarea de la red
                    tne = tn->getEndTask();
                    // Recorremos todas las tareas de la red
                    for(tnb=tn->getBeginTask();tnb!=tne;tnb++) {
                            // Obtenemos la cabecera de la tarea de la red de tareas
                            TaskHeader * th = new TaskHeader(this, (const TaskHeader*) *tnb);
                            // Comprobamos que provenga de la misma tarea que de la que editamos el nombre
                            // y si es asi cambiamos el nombre
                            if(th->getId() == id) {
                                (*th).setName(n);
                            }
                    }

                }

            }

        }

        // CAMBIAMOS EL NOMBRE DE LA TAREA
        Task * t = (Task *) domain->getTaskMetaID(id, metaid);
        (*t).setName(n);

    }

}

/**************************************************************
******************* Funciones de Varias  **********************
***************************************************************/

const char * Engine::printDomain(void) {
    //Valor devuelto
    scratch = "";
    //Iteradores
    tasktablecit b, e;

    // Obtenemos el apuntador a la ultima tarea
    e = domain->getEndTask();

    //Recorremos todas las tareas, primero en busqueda de las compuestas y luego en busqueda de las primitivas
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
