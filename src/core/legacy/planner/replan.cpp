#include "core/legacy/planner/replan.hh"
#include "core/domain/problem.hh"

bool RePlan::undoUntilDepth(int depth) {

//    StackNode * next=0;
//
//    int cd = p->stack.size();
//    // while the depth passed as argument is not reached
//    while(cd >= depth){
//	// if the loop is entered again and there is something left to delete
//	if(next){
//	    delete next;
//	    next = 0;
//	}
//	// if no elements are left in the stack an error occurred
//	if( p->stack.empty())
//	{
//	    p->plan.clear();
//	    return false;
//	}
//	next = p->stack.back();
//	p->stack.pop_back();
//
//	// we save the information of the decision taken previously
//	OldDecision * od = new OldDecision(next,p->tasknetwork);
//	oldDecisions.push_back(od);
//    
//	// We undo the changes caused in the planning stage
//	if(!p->isTimed())
//	    next->undo(p->tasknetwork,&( p->plan));
//	else
//	    next->undo(p->tasknetwork,&( p->plan), p->stp);
//	cd--;
//    }
//    // We restore the current depth, so that all the
//    // decisions can be applied from the beginning.
//    if(next){
//	StackNode * sn = new StackNode(next);
//	sn->restoreAllDP();
//	p->stack.push_back(sn);
//	delete next;
//    }
//    else
//	return false;
    return true;
};

bool RePlan::repairUnification(int depth, int uni){
//    maxDepth = depth;
//    seluni = uni;
//    deleteOldDecisions();
//    if(!undoUntilDepth(depth)){
//	abort();
//    }
//
//
//
//    posOD = oldDecisions.size() -1;
//
//    if(! p->mainLoop()){
//	p->plan.clear();
//	return false;
//    }
//
//    p->printPlan(&cerr);

    return true;
};

void RePlan::deleteOldDecisions(void){
    for_each(oldDecisions.begin(),oldDecisions.end(),Delete<OldDecision>());
};

//int RePlan::selectUnification(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan){
//    if((int)p->stack.size() < maxDepth)
//	return -2;
//    if(seluni != -1){
//	int s = seluni;
//	seluni = -1;
//	return s;
//    }
//    else
//	return Selector::selectUnification(state,sn,tn,plan);
//};

int RePlan::selectFromAgenda(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan){
    // Check whether the node we are at coincides with the node of the old plan
    // if so, try to take the same decision as was taken before.
    // Otherwise, try to analyse the old search tree looking for
    // decisions similar to the one we have to take now.

//    current = p->stack.back();
//    tope = oldDecisions[posOD];
//    posOD--;
//
//    // Choose the same decision as was taken before
//    const Task * t = tope->task_selected;
//    const Task * t2 = 0;
//    int s = current->agenda.size();
//
//    for(int i=0; i<s; i++){
//	t2 = p->tasknetwork->getTask(current->agenda[i].first);
//	if(match(t,t2))
//	    return current->agenda[i].first;
//	}
//    abort();
    return 0;
};

int RePlan::selectTask(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan){

//    const Task * t = p->tasknetwork->getTask(current->taskid);
//    const Task * th = tope->task_selected; 
//
//    if(match(t,th)){
//	int s = current->offspring->size(); 
//	for(int i =0; i<s; i++){
//	    if((*(current->offspring))[i]->getMetaId() == th->getMetaId())
//		return i;
//	}
//    }
//    abort();
    return 0;
};

int RePlan::selectMethod(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan){
//    const Task * t = p->tasknetwork->getTask(current->taskid);
//    const Task * th = tope->task_selected; 
//
//    if(match(t,th)){
//	int s = current->methods->size(); 
//	for(int i =0; i<s; i++){
//	    if((*(current->methods))[i]->getMetaId() == tope->method_id)
//		return i;
//	}
//    }
//    abort();
    return 0;
};

int RePlan::selectUnification(State * state, const StackNode * sn, const TaskNetwork * tn, const TPlan * plan){

//    const Task * t = p->tasknetwork->getTask(current->taskid);
//    const Task * th = tope->task_selected; 
//    unifierit i, e;
//    int j;
//
//    if(match(t,th)){
//	if(tope->u){
//	    //cerr << current->utable->countUnifiers() << endl;
//	    //tope->u->print(&cerr);
//	    //cerr << "--------------------------------" << endl;
//	    e = current->utable->getUnifierEnd();
//	    for(i= current->utable->getUnifierBegin(),j=0; i != e; i++,j++){
//		//(*i)->print(&cerr);
//		if((*i)->equal(tope->u))
//		    return j;
//	    }
//	}
//    }
//    abort();
    return 0;
};

double RePlan::compareAgenda(StackNode * a, StackNode * b){
//    double valoracion = 0;
//    bool encontrado;
//
//    int i,j,ej, ei = a->explored.size();
//
//    // if the lists have the same size we give it +2
//    if(a->explored.size() == b->explored.size() && a->agenda.size() == b->agenda.size())
//	valoracion += 2;
//
//    // if they are not equal but their sum is, we give it +1
//    else if(a->explored.size() + a->agenda.size() == b->explored.size() + b->agenda.size())
//	valoracion += 1;
//
//
//    bool first = true;
//    int lastIndex = -1;
//    // traverse the explored list of a
//    for(i=0;i<ei;i++){
//	// traverse the explored list of b
//	ej = b->explored.size();
//	encontrado = false;
//	for(j=0;j<ej && !encontrado;j++){
//	    if(eqpair(a->explored[i],b->explored[j])){
//		if(first || lastIndex +1 != j){
//		    // +1 for being equal +1 for being in the same list
//		    valoracion += 2;
//		    first = false;
//		}
//		else
//		    // +1 for being equal +1 for being in the same list +1 for being a hit
//		    // in a row
//		    valoracion +=3;
//		lastIndex = j;
//		encontrado = true;
//	    }
//	}
//	// traverse the agenda list of b
//	ej = b->agenda.size();
//	for(j=0;j<ej && !encontrado;j++){
//	    if(eqpair(a->explored[i],b->agenda[j])){
//		if(first || lastIndex +1 != j){
//		    // +1 for being equal 
//		    valoracion++;
//		    first = false;
//		}
//		else
//		    // +1 for being equal +1 for being a consecutive hit
//		    valoracion +=2;
//		lastIndex = j;
//		encontrado = true;
//	    }
//	}
//	if(!encontrado){
//	    lastIndex = -1;
//	    first = true;
//	}
//    }
//
//    first = true;
//    lastIndex = -1;
//    ei = a->agenda.size();
//    // traverse the agenda list of a
//    for(i=0;i<ei;i++){
//	// traverse the agenda list of b
//	ej = b->agenda.size();
//	encontrado = false;
//	for(j=0;j<ej && !encontrado;j++){
//	    if(eqpair(a->agenda[i],b->agenda[j])){
//		if(first || lastIndex +1 != j){
//		    // +1 for being equal +1 for being in the same list
//		    valoracion += 2;
//		    first = false;
//		}
//		else
//		    // +1 for being equal +1 for being in the same list +1 for being a hit
//		    // in a row
//		    valoracion +=3;
//		lastIndex = j;
//		encontrado = true;
//	    }
//	}
//	// traverse the explored list of b
//	ej = b->explored.size();
//	int last = ej-1;
//	for(j=0;j<ej && !encontrado;j++){
//	    if(eqpair(a->agenda[i],b->explored[j])){
//		if(first || lastIndex +1 != j){
//		    // +1 for being equal 
//		    valoracion++;
//		    first = false;
//		}
//		else
//		    // +1 for being equal +1 for being a consecutive hit
//		    valoracion +=2;
//		lastIndex = j;
//		encontrado = true;
//		if(j == last){ 
//		    // if the last one explored in b is still unexplored in the pending agenda
//		    // of a, we give +5 because it is the next one we will try to explore
//		    valoracion += 5;
//		}
//	    }
//	}
//	if(!encontrado){
//	    lastIndex = -1;
//	    first = true;
//	}
//    }
//
//    return valoracion/(7.0 + (a->agenda.size() + a->explored.size())*3.0);
    return 0;
};

//gislist * RePlan::searchNode(StackNode * n, vector<StackNode *> * l, int from){
//    gislist * candidates = new gislist;
//    
//    // take the task out of the task network
//    const Task * t = p->tasknetwork->getTask(n->taskid);
//    const TaskHeader * th; 
//
//    int i, s = l->size();
//    for(i=from;i<s;i++){
//	th = (*l)[i]->task_selected;
//	if(match(t,th))
//	    candidates->push_front(i);
//    }
//    return candidates;
//};

bool RePlan::match(const Task * t , const Task * th){
//    if(t->getId() == th->getId()){
//	// if they unify we already have a candidate
//	if(unify(t->getParameters(),th->getParameters())){
//	    return true;
//	}
//    }
    return false;
};
