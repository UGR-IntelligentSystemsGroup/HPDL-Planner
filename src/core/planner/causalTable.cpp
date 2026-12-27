#include "core/planner/causalTable.hh"
#include "core/htn/task.hh"
#include "core/htn/primitivetask.hh"
#include <stdexcept>
#include <sstream>

CausalTable causalTable; 

void CausalTable::clean(void){
    cldite i, e;
    clid_ite ii, ie;

    ie = invConsumed.end();
    for(ii=invConsumed.begin();ii!=ie;ii++){
        (*ii).second->clear();
        delete (*ii).second;
    }
    invConsumed.clear();

    e = consumed.end();
    for(i=consumed.begin();i!=e;i++){
        (*i).second->clear();
        delete (*i).second;
    }
    consumed.clear();

    e = produced.end();
    for(i=produced.begin();i!=e;i++){
        (*i).second->clear();
        delete (*i).second;
    }
    produced.clear();
};

CausalTable::~CausalTable(void){
    this->clean();
};


struct AddCRef{
    CLDictionary * prod;
    CLTable * v;

    AddCRef(CLTable * a, CLDictionary * p){
        v = a;
        prod = p;
    };

    void operator()(Causal * c){
        v->push_back(c);
        cldite j = prod->find(c->getProducer());
        if(j != prod->end())
            (*j).second->push_back(c);
    };
};

UndoCLinks * CausalTable::addCausalLinks(const Task * consumer, CLTable * t){
    // We insert into consumed, as is, we only have to copy the vector.
    // as for produced we have to add the new references.
    UndoCLinks * u = new UndoCLinks;

    CLTable * a = new CLTable;


    if (consumer == 0) {
        throw std::logic_error("CausalTable::addCausalLinks Null pointer");
    }
    consumed[consumer] = a;
    produced[consumer] = new CLTable;
    u->key = consumer;

    if(t)
        for_each(t->begin(),t->end(),AddCRef(a,&produced));

    cltcite bc,ec;
    if(t){
        ec = t->end();
        // we walk the causal links that are not part of the timeline
        for(bc=t->begin();bc!=ec;bc++){
            if(invConsumed.find((*bc)->getLiteral()->getId()) == invConsumed.end()){
                invConsumed.insert(make_pair((*bc)->getLiteral()->getId(),new CLTable));
            }
            invConsumed[(*bc)->getLiteral()->getId()]->push_back((*bc));
        }
    }

    return u;
};

bool CausalTable::eraseCausalLinks(const Task * consumer){
    bool error = false;



    cldite i, k;
    cltite j, je;
    cltite t, te;
    clid_ite kk;
    Causal * ptr;
    const Task * tp;
    bool encontrado;
    const LiteralEffect * l;

    // We walk the consumed causal links. The tasks that produce
    // them are looked up, and the causal link is removed
    // from its hash table.
    i = consumed.find(consumer);
    if(i != consumed.end()){
        je = (*i).second->end();
        for(j=(*i).second->begin(); j != je; j++){
            ptr = (*j);
            tp = (const Task *) ptr->getProducer();
            k = produced.find(tp);
            if (k != produced.end()) {
                // I have already captured the task that produces the
                // link. Now we have to look in its associated vector
                // for the causal link and delete it.
                te = (*k).second->end();
                t = (*k).second->begin();
                encontrado = false;
                while(t != te) {
                    t = std::find(t,te,ptr);
                    if (t != te) {
                        t = (*k).second->erase(t);
                        encontrado = true;
                        te = (*k).second->end();
                    }
                }
                if(!encontrado){
                    throw std::logic_error("CausalTable::eraseCausalLinks (1) Causal Link structure is inconsistent!");
                }
            } // if produced

            // The same with the table indexed by
            // the consumed literal.
            l = (const LiteralEffect *) ptr->getLiteral();
            kk = invConsumed.find(l->getId());
            if (kk != invConsumed.end()) {
                // I have the link. Now look for the causal link
                // associated to the task we are eliminating and
                // delete it.
                te = (*kk).second->end();
                t = (*kk).second->begin();
                encontrado = false;
                while(t != te) {
                    t = std::find(t,te,ptr);
                    if (t != te) {
                        t = (*kk).second->erase(t);
                        encontrado = true;
                        te = (*kk).second->end();
                    }
                }
                if(!encontrado){
                    throw std::logic_error("CausalTable::eraseCausalLinks (2) Causal Link structure is inconsistent!");
                }
            } // if invConsumed
        } // end of the for
    } // end of the if
    else {
        error = true;
    }

    i = consumed.find(consumer);
    if (i != consumed.end()){
        delete (*i).second;
        consumed.erase(i);
    }
    else {
        error = true;
    }

    i = produced.find(consumer);
    if (i != produced.end()){
        if(!((*i).second->empty())){
            throw std::logic_error("CausalTable::eraseCausalLinks: (3) Causal Link structure is inconsistent!");
        }
        delete (*i).second;
        produced.erase(i);
    }
    else {
        error = true;
    }

    return error;
};

const CLTable* CausalTable::getConsumedLinks(const Task * p) const{
    cldcite i;

    i= consumed.find(p);
    if(i != consumed.end())
        return (*i).second;
    else
        return 0;
};

const CLTable * CausalTable::getLinks(const LiteralEffect * e) const{
    cclid_ite i;

    i= invConsumed.find(e->getId());
    if(i != invConsumed.end())
        return (*i).second;
    else
        return 0;
};

void CausalTable::plot(ostream * os) const{
    cldcite i, ie;
    cltcite j, je;
    const Task * t;
    const Causal * c;

    *os << "digraph plan {" << endl;
    *os << "n0" << "[label=\"" << "initial state" << "\",color=red,shape=box]" << endl;

    ie = consumed.end();
    for(i = consumed.begin(); i != ie; i++){
        if(!(*i).second->empty()){
            c = (*i).second->front();
            t = c->getConsumer();
            if(t->isPrimitiveTask())
                *os << "n" << t << "[label=\"" << t->getName() << "\",color=green,shape=box]" << endl;
            else 
                *os << "n" << t << "[label=\"" << t->getName() << "\",color=blue,shape=box]" << endl;
        }
    }

    ie = consumed.end();
    for(i = consumed.begin(); i != ie; i++){
        je = (*i).second->end();
        for(j = (*i).second->begin(); j != je; j++){
            *os << "n" << (*j)->getProducer() << " -> " << "n" << (*j)->getConsumer();
            *os << " [label=\"";
            (*j)->getLiteral()->printL(os ,0);
            *os << "\",color=black,fontsize=8]" << endl;
        }
    }

    *os << "}";
};






