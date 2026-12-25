#include "core/htn/tasknetwork.hh"
#include <string>
#include <iostream>
#include <sstream>
#include "core/domain/domain.hh"
#include "input/papi.hh"

//Variable to control the printing
extern bool PRINTING_TASKSNETWORK;

bool LAST_TASK_PRINT_SEC = false;

TaskNetwork::TaskNetwork(Engine * e) : SessionObject(e) {
    // create the 0 start and end symbols
    succ.push_back(new vector<int> );
    pred.push_back(new vector<int> );
}

TaskNetwork::TaskNetwork(Engine * e, Task * t) : SessionObject(e) {
    succ.push_back(new vector<int> );
    pred.push_back(new vector<int> );
    tasklist.push_back(t);
    invalid.push_back(false);
    inmediate.push_back(false);
    backtracking.push_back(false);
    succ.push_back(new vector<int> );
    pred.push_back(new vector<int> );
    // the successor of 0 is 1, the newly inserted
    // task
    succ[0]->push_back(1);
    succ[1]->push_back(0);
    pred[1]->push_back(0);
    pred[0]->push_back(1);
}

TaskNetwork::TaskNetwork(Engine * e, vector<Task *> * vt, bool parallel) : SessionObject(e) {
    if (parallel) {
        // the structures to keep the 0 are created
        succ.push_back(new vector<int> );
        pred.push_back(new vector<int> );

        // the tasks from the vector are added.
        for_each(vt->begin(), vt->end(), AddV<Task> (&tasklist));

        // since they are parallel they all start at 0
        // and reach 0
        int s = tasklist.size();
        for (int i = 1; i <= s; i++) {
            succ[0]->push_back(i);
            pred[0]->push_back(i);
            // create the data structures
            succ.push_back(new vector<int> );
            pred.push_back(new vector<int> );
            succ[i]->push_back(0);
            pred[i]->push_back(0);
        }
        invalid.insert(invalid.end(), s, false);
        inmediate.insert(inmediate.end(), s, false);
        backtracking.insert(backtracking.end(), s, false);
    } else {
        // if they are sequential, some are placed behind
        // the others
        for_each(vt->begin(), vt->end(), AddV<Task> (&tasklist));
        int s = tasklist.size();
        for (int i = 0; i <= s; i++) {
            succ.push_back(new vector<int> );
            pred.push_back(new vector<int> );
            if (i == s)
                succ[i]->push_back(0);
            else
                succ[i]->push_back(i + 1);
            if (!i)
                pred[i]->push_back(s);
            else
                pred[i]->push_back(i - 1);
        }
        invalid.insert(invalid.end(), s, false);
        inmediate.insert(inmediate.end(), s, false);
        backtracking.insert(backtracking.end(), s, false);
    }
}

struct CloneVINT {
    vector<vector<int> *> * v;
    CloneVINT(vector<vector<int> *> * par) {
        v = par;
    }
    ;
    void operator()(const vector<int> * aux) {
        if (aux)
            v->push_back(new vector<int> (*aux));
        else
            v->push_back(new vector<int> );
    }
    ;
};

TaskNetwork::TaskNetwork(Engine * e, const TaskNetwork * other) : SessionObject(e),
    inmediate(other->inmediate), invalid(other->invalid), backtracking(
            other->backtracking) {
    for_each(other->tasklist.begin(), other->tasklist.end(), CloneV<Task> (
            &tasklist));
    for_each(other->succ.begin(), other->succ.end(), CloneVINT(&succ));
    for_each(other->pred.begin(), other->pred.end(), CloneVINT(&pred));
    for_each(other->constraintref.begin(), other->constraintref.end(),
            CloneVINT(&constraintref));
    // now the constraints
    for_each(other->tconstraints.begin(), other->tconstraints.end(), CloneVCT(
            &tconstraints));
}
;

struct UnaryAdd {
    int constant;
    UnaryAdd(int c) {
        constant = c;
    }
    ;

    int operator()(int & ref) {
        return ref + constant;
    }
    ;
};

void TaskNetwork::join(TaskNetwork * other) {
    // we join two task networks sequentially
    // The end point of this becomes the start point of other.
    // The end point of this will be the new end point.

    // I save the size before doing the join.
    int s = tasklist.size();
    // I copy the task list of other into this.
    for_each(other->tasklist.begin(), other->tasklist.end(), AddV<Task> (
            &tasklist));

    // We copy, readjusting the indices, the predecessors and
    // successors of other into this. Except the initial/final task mark.
    intvit i, e;
    vector<vector<int> *>::iterator j, je;

    je = other->succ.end();
    for (j = other->succ.begin() + 1; j != je; j++) {
        succ.push_back(new vector<int> );
        e = (*j)->end();
        for (i = (*j)->begin(); i != e; i++)
            if ((*i) != 0)
                succ.back()->push_back((*i) + s);
            else
                succ.back()->push_back(0);
    }

    je = other->pred.end();
    for (j = other->pred.begin() + 1; j != je; j++) {
        pred.push_back(new vector<int> );
        e = (*j)->end();
        for (i = (*j)->begin(); i != e; i++)
            if ((*i) != 0)
                pred.back()->push_back((*i) + s);
            else
                pred.back()->push_back(0);
    }

    // The predecessors in this of 0 (the end mark) will now have as
    // successors the initial tasks of other (successors of 0, the start mark)
    // (0 acts both as start and as end mark, being interpreted according
    // to whether we speak of predecessors or successors).
    //
    // The reverse also happens: the predecessors of the initial tasks of
    // other are now the final tasks of this.
    intvit k, oe;
    e = pred[0]->end();
    oe = other->succ[0]->end();
    for (k = other->succ[0]->begin(); k != oe; k++) {
        pred[(*k) + s]->clear();
    }

    for (i = pred[0]->begin(); i != e; i++) {
        // we prepare the d.s., we delete the previous links
        succ[(*i)]->clear();

        // we make the new links
        for (k = other->succ[0]->begin(); k != oe; k++) {
            succ[(*i)]->push_back((*k) + s);
            pred[(*k) + s]->push_back((*i));
        }
    }

    // The successors of the initial task remain the same
    // but not the predecessors of the final task
    pred[0]->clear();
    e = other->pred[0]->end();
    for (i = other->pred[0]->begin(); i != e; i++) {
        pred[0]->push_back((*i) + s);
    }

    // we copy other auxiliary structures, the invalid list
    // and the immediate list
    invalid.insert(invalid.end(), other->invalid.begin(), other->invalid.end());
    inmediate.insert(inmediate.end(), other->inmediate.begin(),
            other->inmediate.end());

    backtracking.insert(backtracking.end(), other->backtracking.begin(),
            other->backtracking.end());
    // we clean the data structures of other, to avoid deleting
    // data structures that I am using
    other->tasklist.clear();
    for_each(other->succ.begin(), other->succ.end(), DeleteVector<int> ());
    other->succ.clear();
    for_each(other->pred.begin(), other->pred.end(), DeleteVector<int> ());
    other->pred.clear();

    int oldsize = other->constraintref.size();
    constraintref.insert(constraintref.end(), other->constraintref.begin(),
            other->constraintref.end());
    other->constraintref.clear();
    for (int i = 0; i < oldsize; i++)
        transform(other->constraintref[i]->begin(),
                other->constraintref[i]->end(),
                other->constraintref[i]->begin(), UnaryAdd(s));
    tconstraints.insert(tconstraints.end(), other->tconstraints.begin(),
            other->tconstraints.end());
    other->tconstraints.clear();

}

void TaskNetwork::merge(TaskNetwork * other) {
    intvit i, e;
    int s = tasklist.size();
    for_each(other->tasklist.begin(), other->tasklist.end(), AddV<Task> (
            &tasklist));

    // Two task networks must be joined in parallel.
    // Therefore their start and end points must be joined
    // marked by the task with id 0
    //
    // We copy, readjusting the indices, the successors of the initial task
    // of the task network we are joining with
    e = other->succ[0]->end();
    for (i = other->succ[0]->begin(); i != e; i++)
        succ[0]->push_back(s + *i);

    // and the predecessors of the final task
    e = other->pred[0]->end();
    for (i = other->pred[0]->begin(); i != e; i++)
        pred[0]->push_back(s + *i);

    // now we copy the rest of the links readjusting
    // the indices
    vector<vector<int> *>::iterator j, je;

    je = other->succ.end();
    for (j = other->succ.begin() + 1; j != je; j++) {
        succ.push_back(new vector<int> );
        e = (*j)->end();
        for (i = (*j)->begin(); i != e; i++)
            if ((*i) != 0)
                succ.back()->push_back((*i) + s);
            else
                succ.back()->push_back(0);
    }

    je = other->pred.end();
    for (j = other->pred.begin() + 1; j != je; j++) {
        pred.push_back(new vector<int> );
        e = (*j)->end();
        for (i = (*j)->begin(); i != e; i++)
            if ((*i) != 0)
                pred.back()->push_back((*i) + s);
            else
                pred.back()->push_back(0);
    }

    // we copy other auxiliary structures, the invalid list
    // and the immediate list
    invalid.insert(invalid.end(), other->invalid.begin(), other->invalid.end());
    inmediate.insert(inmediate.end(), other->inmediate.begin(),
            other->inmediate.end());

    backtracking.insert(backtracking.end(), other->backtracking.begin(),
            other->backtracking.end());

    // we clean the data structures of other, to avoid deleting
    // data structures that I am using
    other->tasklist.clear();
    for_each(other->succ.begin(), other->succ.end(), DeleteVector<int> ());
    other->succ.clear();
    for_each(other->pred.begin(), other->pred.end(), DeleteVector<int> ());
    other->pred.clear();

    int oldsize = other->constraintref.size();
    constraintref.insert(constraintref.end(), other->constraintref.begin(),
            other->constraintref.end());
    other->constraintref.clear();
    for (int i = 0; i < oldsize; i++)
        transform(other->constraintref[i]->begin(),
                other->constraintref[i]->end(),
                other->constraintref[i]->begin(), UnaryAdd(s));
    tconstraints.insert(tconstraints.end(), other->tconstraints.begin(),
            other->tconstraints.end());
    other->tconstraints.clear();

}

TaskNetwork::~TaskNetwork(void) {
    for_each(tasklist.begin(), tasklist.end(), Delete<Task> ());
    for_each(succ.begin(), succ.end(), DeleteVector<int> ());
    for_each(pred.begin(), pred.end(), DeleteVector<int> ());
    for_each(constraintref.begin(), constraintref.end(), DeleteVector<int> ());
    for_each(tconstraints.begin(), tconstraints.end(), DeleteVCT());
}

int TaskNetwork::addTask(Task *t) {
    assert(t != 0);

    tasklist.push_back(t);

    invalid.push_back(false);
    inmediate.push_back(false);
    backtracking.push_back(false);
    succ.push_back(new vector<int> );
    pred.push_back(new vector<int> );
    return tasklist.size();
}

void TaskNetwork::fixTaskNetwork(void) {
    intvvit i, e;
    int c = 1;
    e = pred.end();
    for (i = pred.begin() + 1; i != e; i++, c++)
        if ((*i)->empty()) {
            succ[0]->push_back(c);
            (*i)->push_back(0);
        }

    c = 1;
    e = succ.end();
    for (i = succ.begin() + 1; i != e; i++, c++)
        if ((*i)->empty()) {
            pred[0]->push_back(c);
            (*i)->push_back(0);
        }
}

void TaskNetwork::replacePrimitive(int indexTask, PrimitiveTask * task,
        vector<pair<int, bool> > * agenda,
        vector<pair<bool, pair<int, int> > > * added,
        vector<pair<bool, pair<int, int> > > * deleted) {

    assert(added != 0);
    assert(deleted != 0);
    assert(indexTask < getNumOfNodes() && indexTask >= 0);


    // the new task is inserted and space is opened for the data structure
    tasklist.push_back(task);

    invalid.push_back(false);
    inmediate.push_back(false);
    backtracking.push_back(false);
    succ.push_back(new vector<int> );
    pred.push_back(new vector<int> );
    invalid[indexTask] = true;

    indexTask++;
    int offset = succ.size() - 1;
    vector<int> * v = succ[offset];
    intvit i, j, ee;
    intvit e = succ[indexTask]->end();

    for (i = succ[indexTask]->begin(); i != e; i++) {
        // the successors of indexTask are copied
        // into the successors of the new entry
        v->push_back(*i);
        ee = pred[(*i)]->end();
        // we replace the appearances of indexTask in the
        // predecessors of the successors of indexTask by
        // the new entry
        for (j = pred[(*i)]->begin(); j != ee; j++)
            if ((*j) == indexTask) {
                (*j) = offset;
                added->push_back(make_pair(true, make_pair((*i), offset)));
                deleted->push_back(make_pair(true, make_pair((*i), indexTask)));
                break;
            }
    }

    // the symmetric process
    v = pred[offset];
    e = pred[indexTask]->end();
    for (i = pred[indexTask]->begin(); i != e; i++) {
        v->push_back(*i);
        ee = succ[(*i)]->end();
        for (j = succ[(*i)]->begin(); j != ee; j++)
            if ((*j) == indexTask) {
                (*j) = offset;
                added->push_back(make_pair(false, make_pair((*i), offset)));
                deleted->push_back(make_pair(false, make_pair((*i), indexTask)));
                break;
            }
    }

    // the successors of the primitive task
    // become new goals to solve. They are inserted into the agenda.

    intvrcit ai, ae;

    ae = getSuccREnd(offset);
    for (ai = getSuccRBegin(offset); ai != ae; ai++) {
        if ((*ai) != 0)
            agenda->push_back(make_pair((*ai) - 1, backtracking[(*ai) - 1]));
    }

}

void TaskNetwork::replaceTN(int indexTask, TaskNetwork * newTN, vector<pair<
        int, bool> > * agenda, vector<pair<bool, pair<int, int> > > * added,
        vector<pair<bool, pair<int, int> > > * deleted) {
    assert(indexTask < getNumOfNodes() && indexTask >= 0);

    tasklistcit e = newTN->getEndTask();
    tasklistcit i;

    // The new tasks are added, note that they are not cloned.
    // THIS FUNCTION IS MEANT TO BE APPLIED TO THE TASK NETWORK THAT
    // REPRESENTS THE PLAN, NOT TO THE TASK NETWORKS CONTAINED IN
    // THE METHODS.
    int oldsize = tasklist.size();

    for (i = newTN->getBeginTask(); i != e; i++) {
        tasklist.push_back(*i);
        invalid.push_back(false);
        succ.push_back(new vector<int> );
        pred.push_back(new vector<int> );
    }

    inmediate.insert(inmediate.end(), newTN->inmediate.begin(),
            newTN->inmediate.end());
    int btsize = backtracking.size();
    backtracking.insert(backtracking.end(), newTN->backtracking.begin(),
            newTN->backtracking.end());
    if (backtracking[indexTask])
        fill(backtracking.begin() + btsize, backtracking.end(), true);

    // copy the tables of newTN, it is assumed that in newTN there are no invalids
    // so I do not take them into account. Position 0 is not copied. The
    // indices are renamed.

    intvit ite, ee, ee2, ite2;
    vector<int> * v;
    int s = newTN->getNumOfNodes();
    int offset = oldsize;
    for (int c = 1; c <= s; c++) {
        ee = newTN->getPredEnd(c);
        v = pred[c + offset];
        for (ite = newTN->getPredBegin(c); ite != ee; ite++) {
            if ((*ite) != 0)
                v->push_back((*ite) + offset);
        }

        ee = newTN->getSuccEnd(c);
        v = succ[c + offset];
        for (ite = newTN->getSuccBegin(c); ite != ee; ite++) {
            if ((*ite) != 0)
                v->push_back((*ite) + offset);
        }
    }

    invalid[indexTask] = true;
    indexTask++;

    // the successors of the initial task (0) in NewTN
    // become new goals to solve. They are inserted into the agenda.

    intvrcit ai, ae;

    ae = newTN->getSuccREnd(0);
    for (ai = newTN->getSuccRBegin(0); ai != ae; ai++) {
        agenda->push_back(make_pair((*ai) + offset - 1, backtracking[(*ai)
                + offset - 1]));
    }

    // the predecessors of the first tasks of the NewTN network
    // are the predecessors of the task we are going to replace
    ee2 = newTN->getSuccEnd(0);
    for (ite2 = newTN->getSuccBegin(0); ite2 != ee2; ite2++) {
        v = pred[(*ite2) + offset];
        ee = pred[indexTask]->end();
        for (ite = pred[indexTask]->begin(); ite != ee; ite++)
            v->push_back((*ite));
    }

    // the symmetric one
    ee2 = newTN->getPredEnd(0);
    for (ite2 = newTN->getPredBegin(0); ite2 != ee2; ite2++) {
        v = succ[(*ite2) + offset];
        ee = succ[indexTask]->end();
        for (ite = succ[indexTask]->begin(); ite != ee; ite++)
            v->push_back((*ite));
    }
    //Delete indexTask in the lists where it appears and replace them
    //by the successors and predecessors of 0 of newTN where appropriate
    //(effect of inserting the network and invalidating indexTask

    ee = succ[indexTask]->end();
    for (ite = succ[indexTask]->begin(); ite != ee; ite++) {
        v = pred[(*ite)];
        ee2 = v->end();
        for (ite2 = v->begin(); ite2 != ee2; ite2++) {
            if ((*ite2) == indexTask) {
                deleted->push_back(make_pair(true, make_pair((*ite), (*ite2))));
                v->erase(ite2);
                break;
            }
        }

        ee2 = newTN->getPredEnd(0);
        for (ite2 = newTN->getPredBegin(0); ite2 != ee2; ite2++) {
            added->push_back(make_pair(true,
                    make_pair((*ite), (*ite2) + offset)));
            v->push_back((*ite2) + offset);
        }
    }

    // the symmetric one
    ee = pred[indexTask]->end();
    for (ite = pred[indexTask]->begin(); ite != ee; ite++) {
        v = succ[(*ite)];
        ee2 = v->end();
        for (ite2 = v->begin(); ite2 != ee2; ite2++) {
            if ((*ite2) == indexTask) {
                deleted->push_back(make_pair(false, make_pair((*ite), (*ite2))));
                v->erase(ite2);
                break;
            }
        }

        ee2 = newTN->getSuccEnd(0);
        for (ite2 = newTN->getSuccBegin(0); ite2 != ee2; ite2++) {
            added->push_back(make_pair(false, make_pair((*ite), (*ite2)
                    + offset)));
            v->push_back((*ite2) + offset);
        }
    }

}

void TaskNetwork::restoreTo(int n) {
    tasklist.erase(tasklist.begin() + n, tasklist.end());
    invalid.erase(invalid.begin() + n, invalid.end());
    inmediate.erase(inmediate.begin() + n, inmediate.end());
    backtracking.erase(backtracking.begin() + n, backtracking.end());
    for_each(succ.begin() + (n + 1), succ.end(), DeleteVector<int> ());
    succ.erase(succ.begin() + (n + 1), succ.end());
    for_each(pred.begin() + (n + 1), pred.end(), DeleteVector<int> ());
    pred.erase(pred.begin() + (n + 1), pred.end());
}

void TaskNetwork::undoReplace(int oldsize,
        vector<pair<bool, pair<int, int> > > * lAdded, vector<pair<bool, pair<
                int, int> > > * lDeleted) {

    int actualsize = getNumOfNodes();
    restoreTo(oldsize);

    actualsize = getNumOfNodes();

    // the previously added ones are now deleted.
    vector<pair<bool, pair<int, int> > >::const_iterator i, e;
    vector<int>::iterator j, k;

    e = lAdded->end();
    for (i = lAdded->begin(); i != e; i++) {
        if ((*i).first) {
            if (((*i).second.first) <= actualsize) {
                k = pred[(*i).second.first]->end();
                for (j = pred[(*i).second.first]->begin(); j != k; j++)
                    if ((*j) == (*i).second.second) {
                        pred[(*i).second.first]->erase(j);
                        break;
                    }
            }
        } else {
            if (((*i).second.first) <= actualsize) {
                k = succ[(*i).second.first]->end();
                for (j = succ[(*i).second.first]->begin(); j != k; j++)
                    if ((*j) == (*i).second.second) {
                        succ[(*i).second.first]->erase(j);
                        break;
                    }
            }
        }

    }

    // the previously deleted ones are now added
    e = lDeleted->end();
    for (i = lDeleted->begin(); i != e; i++) {
        if ((*i).first)
            pred[(*i).second.first]->push_back((*i).second.second);
        else
            succ[(*i).second.first]->push_back((*i).second.second);
    }

    assert(lDeleted->size() > 0);
    e = lDeleted->begin();
    invalid[(*e).second.second - 1] = false;
}
;

void TaskNetwork::print(ostream * out, int nindent) {

    int i;
    bool PRINT_NUMBERTYPE2, PRINT_OBJECTTYPE2, PRINT_DEFINEDTYPES2;

    PRINTING_TASKSNETWORK = true;

    //We initialise the global variables needed for the printing
    writed = new bool[succ.size()];
    for (i = 0; i < (int) succ.size(); i++)
        writed[i] = false;

    rightKey = new bool[succ.size() + 1];
    for (i = 0; i < (int) succ.size() + 1; i++)
        rightKey[i] = false;

    leftKey = new bool[succ.size() + 1];
    for (i = 0; i < (int) succ.size() + 1; i++)
        leftKey[i] = false;

    string stabs(nindent, ' ');

    //Save the old values
    PRINT_NUMBERTYPE2 = PRINT_NUMBERTYPE;
    PRINT_OBJECTTYPE2 = PRINT_OBJECTTYPE;
    PRINT_DEFINEDTYPES2 = PRINT_DEFINEDTYPES;

    //Set the new values
    PRINT_NUMBERTYPE = false;

    *out << stabs << ":tasks (" << endl;
    print(out, 0, nindent + NINDENT);
    *out << stabs << ")" << endl;

    //Restore the previous values
    PRINT_NUMBERTYPE = PRINT_NUMBERTYPE2;
    PRINT_OBJECTTYPE = PRINT_OBJECTTYPE2;
    PRINT_DEFINEDTYPES = PRINT_DEFINEDTYPES2;

    PRINTING_TASKSNETWORK = false;
    delete writed;
}

void TaskNetwork::printDebug(ostream * out) const {

    *out << "Lista de tareas: " << endl;
    for (int j = 0; j != (int) tasklist.size(); j++) {
        *out << "[" << j << "] ";
        if (invalid[j])
            *out << "<i> ";
        tasklist[j]->printHead(out);
    }

}

vector<int> TaskNetwork::getConvergenceNodes(int id_root, int id_limit) const {

    int i;
    int new_branchs;
    vector<int> convergence_nodes;

    new_branchs = 0;
    // We have to start at node 1 and end at 0
    // since node 0 may be the last one used to make an end
    for (i = 1; i < (int) succ.size(); i++) {
        //If it is a convergence node
        if (pred[i]->size() > 1) {
            if (hasThisSuccesor(id_root, i) || i == 0) { //We add i=0 for the case where they end in the fictitious node 0
                if (new_branchs == 0) {
                    convergence_nodes.push_back(i);
                } else {
                    new_branchs--;
                }
            }
        }
        if (hasThisSuccesor(id_root, i) && succ[i]->size() > 1)
            new_branchs++;
    }
    //As mentioned before, now we check whether node 0
    //is convergent for id_root, since if the task network ends
    //with several paths they all fictitiously converge in node 0
    //If it is a convergence node
    if (pred[0]->size() > 1) {
        if (new_branchs == 0) {
            convergence_nodes.push_back(i);
        }
        //}
    }

    return convergence_nodes;
}

int TaskNetwork::getLastConvergenceNode(int id_root, int id_limit) const {

    //Searched nodes
    vector<int> convergence_nodes;

    //Searched node (c)
    int c = -1, ct;

    // Counter of the common nodes found
    int n_encontrados = 0;
    // Flag indicating whether the node has been found during the search process
    bool encontrado = false;

    //Iterators
    int i, j;

    // Number of branches for id_root
    int n, nreal;

    n = succ[id_root]->size();

    intvit er, jr;
    intvit *b = new intvit[n];
    intvit *it = new intvit[n];
    intvit *e = new intvit[n];
    intvit g;

    //We save the iterators to the first and last element of the successors
    nreal = 0;
    er = succ[id_root]->end();
    for (jr = succ[id_root]->begin(); jr != er; jr++) {
        if ((*jr) != 0) {
            cout << "Hijo " << nreal << endl;
            b[nreal] = succ[*jr]->begin();
            e[nreal] = succ[*jr]->end();
            nreal++;
        }

    }

    cout << "Encontrados " << nreal << " hijos de " << n << endl;

    //We traverse the whole sequence of the first successor until:
    // - Reaching the end (all the branches converge at the end of the task network)
    // - Reaching a common task c (all the branches converge at the common task c)
    encontrado = false;

    n_encontrados = 0;
    //We traverse all the values of the first branch (reference branch)
    for (j = 0; j < nreal; j++) {
        g = b[j];
        while ((*g) < id_limit && (*g) != 0) {

            if ((*g) != 0) {
                // We are going to look for node ct
                ct = *g;
                //We traverse all the branches
                n_encontrados = 0;
                for (i = 0; i < nreal; i++) {

                    // We traverse branch 'i' looking for the value 'ct'
                    it[i] = b[i];
                    while ((*it[i]) < id_limit && (*it[i]) != 0) {
                        if (*(it[i]) != 0) {
                            if (*(it[i]) == ct) {
                                n_encontrados++;
                                cout << "Valor " << n_encontrados << "/"
                                        << nreal << " encontrado de " << ct
                                        << endl;
                            }
                        }
                        //We move to the next value of branch 'i'
                        it[i] = succ[*(it[i])]->begin();
                    }

                }
                if (n_encontrados == nreal) {
                    encontrado = true;
                    c = ct;
                }
            }

            //We move to the next value of the reference branch
            g = succ[*g]->begin();
        }
    }
    if (!encontrado)
        c = -1;


    return c;

}

bool TaskNetwork::hasThisSuccesor(int id_root, int s) const {
    intvit j, e;
    bool r = false;

    j = succ[id_root]->begin();
    while ((*j) != 0) {
        if (*j == s)
            r = true;
        j = succ[*j]->begin();
    }

    return r;
}

bool TaskNetwork::isFirstSuccesor(int i, vector<int> convergence_nodes) const {

    bool r = true;
    int j;
    intvit b, e;

    //We traverse all the convergence nodes looking for the value 'i'
    for (j = 0; j < (int) convergence_nodes.size(); j++) {

        //We traverse the successors of the convergence nodes
        b = succ[convergence_nodes[j]]->begin();
        while ((*b) != 0) {
            //If the value is the searched one and it is not the position of the searched value it is because we have found
            //the searched value from a branch that is not the one leaving it
            if (*b == convergence_nodes[i] && i != 0)
                r = false;
            b = succ[*b]->begin();
        }
    }

    return r;

}

void TaskNetwork::print(ostream * out, int id_root, int id_limit, int nindent) const {

}

bool TaskNetwork::allFathersPrinted(int tid) const {
    bool r;
    intvit e, i;

    r = true;
    e = pred[tid]->end();
    for (i = pred[tid]->begin(); i != e; i++) {
        if (!writed[*i])
            r = false;
    }

    return r;
}

void TaskNetwork::printArc(ostream *out, int origin, int destiny, int nindent) {

    int i;
    vector<int> convergence_nodes;
    string stabs(nindent, ' ');

    // ///// RIGHT PARENTHESES (To close parallel branches)///////
    if (pred[destiny]->size() > 1)
        *out << ")";

    // //////////////////////// RIGHT BRACKET //////////////////////////////////////
    //If the destination task has more than one father  we close the parallel branch
    // with a parenthesis
    if (pred[destiny]->size() > 1) {
        //If all the fathers have already been written we close the parallel
        //branches with a bracket
        if (allFathersPrinted(destiny)) {
            *out << endl << stabs << "]" << endl << stabs;
            rightKey[destiny] = true;
        }
    }

    // ///// LEFT PARENTHESES (To open parallel branches)///////
    int numParalel = 0;
    int numOpenedParalel = 0;
    if (succ[origin]->size() > 1) {
        // We look for the convergence nodes
        convergence_nodes = getConvergenceNodes(destiny, succ.size());
        for (i = 0; i < (int) convergence_nodes.size(); i++) {
            //If it is the first child of the parallel branch a bracket is printed
            numParalel++;
            if (!leftKey[convergence_nodes[i]]) {
                numOpenedParalel++;
            }
        }
    }
    if (numOpenedParalel < numParalel)
        *out << endl << stabs << "(";

    // ///////////////////// LEFT BRACKET ///////////////////////////////////////
    //If the task contains convergent successors we open the parenthesis
    //for all those convergent successors for which a bracket has not
    //been opened.
    if (succ[origin]->size() > 1) {
        // We look for the convergence nodes
        for (i = 0; i < (int) convergence_nodes.size(); i++) {
            //If it is the first child of the parallel branch a bracket is printed
            if (!leftKey[convergence_nodes[i]]) {
                *out << endl << stabs << "[ (";
                leftKey[convergence_nodes[i]] = true;
            }
        }
    }

}

void TaskNetwork::print(ostream * out, int tid, int nindent) {

    intvit e, i;

    const vector<TCTR> * v;

    if (tid < (int) succ.size()) { // If we have not reached the end

        //We print the node if all its fathers have been printed or if it is the root node
        if ((!writed[tid] && allFathersPrinted(tid)) || tid == 0) {
            v = getTConstraints(tid - 1);
            if (!v->empty())
                *out << "(";
            if (!v->empty())
                for_each(v->begin(), v->end(), PrintCT(out, 1));

            //Base case: we print the task
            if (tid > 0) {
                if (inmediate[tid - 1])
                    *out << "!";
                if (backtracking[tid - 1])
                    *out << "(bt) " << endl;
            }
            if (tid != 0) {
                tasklist[tid - 1]->print(out, nindent); // We subtract one since the node 0 we receive is a fictitious root
            }
            if (!v->empty())
                *out << ")";

            writed[tid] = true; // We mark the node we have just printed as printed


            //We print the arcs and the children
            e = succ[tid]->end();
            for (i = succ[tid]->begin(); i != e; i++) {
                printArc(out, tid, *i, nindent);
                if ((*i) != 0) {
                    //We print the arc going from the father to the child (from 'tid' to 'i')
                    //We print the child 'i'
                    print(out, *i, nindent);
                }
            }

        }
    }

}

void TaskNetwork::toxml(ostream * os, bool primitives, bool compound,
        bool inlines) const {
    XmlWriter * writer = new XmlWriter(os);

    toxml(writer, compound, inlines);

    writer->flush();
    delete writer;
}
;

void TaskNetwork::toxml(XmlWriter * writer, bool primitives, bool compound,
        bool inlines) const {
    // now we add the tasks
    writer->startTag("tasks");

    for (int j = 0; j != (int) tasklist.size(); j++)
        if (!invalid[j]) {
            if (tasklist[j]->isCompoundTask() && compound) {
                tasklist[j]->toxml(writer);
            } else if (tasklist[j]->isPrimitiveTask()
                    && !((PrimitiveTask *) tasklist[j])->isInline()
                    && primitives) {
                tasklist[j]->toxml(writer);
            } else if (tasklist[j]->isPrimitiveTask()
                    && ((PrimitiveTask *) tasklist[j])->isInline() && inlines) {
                tasklist[j]->toxml(writer);
            }
        }

    // close of the tasks tag
    writer->endTag();
}

void TaskNetwork::printAgenda(ostream * out, int nindent, const vector<pair<
        int, bool> > * agenda) const {
    string stabs(nindent, ' ');
    vector<pair<int, bool> >::const_iterator i, e;
    bool printed;

    *out << "Succesors:" << endl;
    printTable(out, &(succ));

    *out << "Task list: " << endl;
    for (int j = 0; j != (int) tasklist.size(); j++) {
        *out << "[" << j+1 << "] ";
        printed = false;
        if (invalid[j]) {
            *out << "(closed)     ";
            printed = true;
        } else {
            e = agenda->end();
            for (i = agenda->begin(); i != e && !printed; i++) {
                if ((*i).first == j) {
                    printed = true;
                    *out << "(agenda)";
                    if ((*i).second)
                        *out << "(bt) ";
                    else
                        *out << "     ";
                }
            }
        }

        if (!printed) {
            *out << "(pending)    ";
        }

        tasklist[j]->printHead(out);
    }

}

void TaskNetwork::printUnifyTask(const char * name,
        const vector<Term *> * args, ostream * out) const {
    for (tasklistcit i = tasklist.begin(); i != tasklist.end(); i++) {
        if (strcasecmp((*i)->getName(), name) == 0)
            if (unify(engine, args, (*i)->getParameters())) {
                (*i)->print(out);
                *out << endl;
            }
    }
}

int TaskNetwork::initializeAgenda(vector<pair<int, bool> > * agenda, int node) const {
    // initialisation

    node++;
    intvrit e = succ[node]->rend();
    for (intvrit i = succ[node]->rbegin(); i != e; i++)
        agenda->push_back(make_pair(*i - 1, backtracking[*i - 1]));

    if (inmediate[node] > 0)
        return inmediate[node];
    else
        return 0;
}

TaskNetwork * TaskNetwork::clone(void) const {
    return new TaskNetwork(engine, this);
}

pkey TaskNetwork::getTermId(const char * name) const {
    pkey result(-1, -1);
    tasklistcit k, e;
    e = tasklist.end();
    for (k = tasklist.begin(); k != e; k++) {
        result = (*k)->getTermId(name);
        if (result.first != -1)
            return result;
    }
    return result;
}

bool TaskNetwork::hasTerm(int id) const {
    for (tasklistcit k = tasklist.begin(); k != tasklist.end(); k++) {
        if ((*k)->hasTerm(id))
            return true;
    }
    return false;
}

void TaskNetwork::renameVars(Unifier * u, VUndo * undo) {
    tasklistcit k, e = tasklist.end();
    for (k = tasklist.begin(); k != e; k++)
        (*k)->renameVars(u, undo);
    for_each(tconstraints.begin(), tconstraints.end(), RVCT(u, undo));
}

void TaskNetwork::printTable(ostream * out, const vector<vector<int> *> * v) {
    int c = 0;
    for (intvvcit i = v->begin(); i != v->end(); i++, c++) {
        *out << "[" << c << "] ";
        for (intvcit j = (*i)->begin(); j != (*i)->end(); j++) {
            *out << (*j) << " ";
        }
        *out << endl;
    }
}

struct NotWellDefined {
    ostream * err;
    bool * changes;
    Engine * engine;

    NotWellDefined(ostream * os, bool * c, Engine * e) {
        err = os;
        changes = c;
        engine = e;
    }
    ;

    bool operator()(const Task * th) {
        if (th->isTaskHeader()) {
            vector<Task *> cand;
            Unifier * u;

            MetaTH * mt =
                    (MetaTH *) engine->getDomain()->metainfo[th->getMetaId()];
            TaskTableRange range;
            tasktablecit i, e;
            range = engine->getDomain()->getTaskRange(th->getId());
            mt->candidates.clear();

            e = range.second;
            for (i = range.first; i != e; i++) {
                Task * t = (*i).second;
                cand.push_back(t);
                u = new Unifier(engine);
                if (unify3(th->getParameters(), t->getParameters(), u))
                    mt->candidates.push_back(t);
                delete u;
            }

            if (mt->candidates.size() == 1) {
                // if there is only one possible candidate
                // and the task is primitive I can advance
                // the unification already
                u = new Unifier(engine);
                unify3(th->getParameters(), mt->candidates[0]->getParameters(),
                        u);
                if (u->hasTypeSubstitutions()) {
                    u->applyTypeSubstitutions(0);
                    *changes = true;
                }
                delete u;
            }
            if (mt->candidates.empty()) {
                *err << "There is no action to acomplish: ";
                th->print(err, 0);
                if (!cand.empty()) {
                    *err << "Possible candidates are:" << endl;
                    vector<Task *>::iterator cb, ce = cand.end();
                    for (cb = cand.begin(); cb != ce; cb++) {
                        (*cb)->printHead(err);
                        *err << " defined near or in:";
                        *err << "["
                                << engine->getAPI()->files[engine->getDomain()->metainfo[(*cb)->getMetaId()]->fileid]
                                << "]";
                        *err << ":"
                                << engine->getDomain()->metainfo[(*cb)->getMetaId()]->linenumber
                                << endl;
                    }
                }
                return true;
            }
        }
        return false;
    }
    ;
};

bool TaskNetwork::isWellDefined(ostream * err, bool * changes) const {
    tasklistcit i, e = tasklist.end();
    i = tasklist.begin();
    bool wd = true;
    while (e != (i = find_if(i, e, NotWellDefined(err, changes, engine)))) {
        wd = false;
        i++;
    }
    return wd;
}

bool TaskNetwork::before(int a, int b) const {
    // if they are equal it is taken as true
    if (a == b)
        return true;
    // if b is less than or equal to 0 it can never go before a
    else if (b <= 0)
        return false;
    else if (a <= 0)
        return false;
    // if the index of a is greater than b, a never goes before b
    else if (a > b)
        return false;

    // b must be some successor of a for a to go before b
    intvit i, e = succ[a]->end();

    for (i = succ[a]->begin(); i != e; i++) {
        if (before(*i, b))
            return true;
    }

    return false;
}

int TaskNetwork::getIndexOf(const Task * t) const {
    tasklistcit i;
    if ((i = find(tasklist.begin(), tasklist.end(), t)) == tasklist.end())
        return -1;
    else
        return distance(tasklist.begin(), i);
}
;

bool TaskNetwork::iAfter(int taskA, int taskB) const {
    intvcit e = succ[taskB]->end();
    for (intvcit i = succ[taskB]->begin(); i != e; i++)
        if ((*i) == taskA)
            return true;
        else if (tasklist[(*i) - 1]->isPrimitiveTask()) {
            if (((PrimitiveTask *) tasklist[(*i) - 1])->getInline()) {
                if (iAfter(taskA, (*i)))
                    return true;
            }
        }
    return false;
}
;

bool TaskNetwork::iBefore(int taskA, int taskB) const {
    intvcit e = pred[taskB]->end();
    for (intvcit i = pred[taskB]->begin(); i != e; i++)
        if ((*i) == taskA)
            return true;
        else if (tasklist[(*i) - 1]->isPrimitiveTask()) {
            if (((PrimitiveTask *) tasklist[(*i) - 1])->getInline()) {
                if (iBefore(taskA, (*i)))
                    return true;
            }
        }
    return false;
}
;

const vector<TCTR> * TaskNetwork::getTConstraints(int index) const {
    static vector<TCTR> ret;
    ret.clear();
    vector<vector<int> *>::const_iterator i, e = constraintref.end(), b =
            constraintref.begin();
    for (i = b; i != e; i++) {
        if (find((*i)->begin(), (*i)->end(), index) != (*i)->end()) {
            ret.push_back(tconstraints[distance(b, i)]);
        }
    }
    return &ret;
}
;

void TaskNetwork::addTConstraint(TCTR & v) {
    tconstraints.push_back(v);
    constraintref.push_back(new vector<int> );
    for (int i = 0; i < (int) tasklist.size(); i++)
        constraintref.back()->push_back(i);
}
;

void TaskNetwork::comprobarEstructura(void) {
    int s, s2, i, j;
    int current_size, index;

    current_size = succ.size();

    s = succ.size();
    for (i = 1; i < s; i++) {
        s2 = succ[i]->size();
        if (!invalid[i - 1])
            for (j = 0; j < s2; j++) {
                index = (*(succ[i]))[j];
                if (index > 0 && index < current_size) {
                    if (invalid[index - 1]) {
                        cerr << "Hay un inv�lido: " << index
                                << " en sucesores de: " << i << endl;
                        exit(0);
                    }
                } else if (index != 0) {
                    cerr << "Indice fuera de rango en sucesores[" << i << "]: "
                            << index << " tama�o: " << current_size << endl;
                    exit(0);
                }
            }
    }

    s = pred.size();
    for (i = 1; i < s; i++) {
        s2 = pred[i]->size();
        if (!invalid[i - 1])
            for (j = 0; j < s2; j++) {
                index = (*(pred[i]))[j];
                if (index > 0 && index < current_size) {
                    if (invalid[index - 1]) {
                        cerr << "Hay un inv�lido: " << index
                                << " en predecesores de: " << i << endl;
                        exit(0);
                    }
                } else if (index != 0) {
                    cerr << "Indice fuera de rango en predecesores[" << i
                            << "]: " << index << " tama�o: " << current_size
                            << endl;
                    exit(0);
                }
            }
    }
}
;

