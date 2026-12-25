#include "core/planner/expansiontree.hh"
#include "core/planner/plan.hh"

ExpansionTree::ExpansionTree(Engine * eng, const TPlan * plan, const TaskNetwork * tn) : SessionObject(eng) {
    TPlan::const_iterator ip, ep = plan->end();
    const Task * t;

    tasklistcit i, e= tn->getEndTask();
    // for each of the primitive tasks in the plan
    for(ip=plan->begin(); ip!=ep; ip++){
	t = tn->getTask(*ip);
	// we insert it into the hash table that keeps the tasks
	// of the expansion tree.
	tree.insert(make_pair((long)t,new NodeTaskTree(t)));

	bool encontrado = false;

	// we walk up the tree structure until we reach the
	// root. We check that the parent tasks above have not 
	// been previously written by another primitive task.
	while(t->getParent() && !encontrado){
	    t = t->getParent();
	    if(tree.find((long) t) == tree.end()){
		tree.insert(make_pair((long)t,new NodeTaskTree(t)));
	    }
	    else
		encontrado = true;
	}
    }

    // during the second round we add the children, and the root tasks
    ttdite id,jd,ed = tree.end();
    for(id=tree.begin(); id!=ed; id++){
	t = (*id).second->task->getParent();
	if(t == 0)
	    roots.push_back((*id).second->task);
	else{
	    jd = tree.find((long)t);
	    if(jd!=ed)
		(*jd).second->children.push_back((*id).second->task);
	}
    }
};

ExpansionTree::~ExpansionTree(void){
    ttdite i,e = tree.end();
    for(i=tree.begin(); i!=e; i++){
	delete (*i).second;
	(*i).second = 0;
    }
};

const NodeTaskTree * ExpansionTree::getNode(int k) const{
    if(engine->getCurrentPlan() && engine->getCurrentPlan()->hasPlan()){
	const Task * t = engine->getCurrentPlan()->getTaskNetwork()->getTask(k);
	ttdcite i = tree.find((long) t);
	if( i == tree.end())
	    return 0;
	else
	    return (*i).second;
    }
    return 0;
};

