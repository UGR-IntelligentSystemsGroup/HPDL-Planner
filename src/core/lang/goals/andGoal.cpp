#include "core/lang/goals/andGoal.hh"
#include <sstream>
#include <string>
#include "core/lang/goals/goal.hh"
#include "core/planner/state.hh"

AndGoal::AndGoal(Engine * e, const AndGoal * ag)
    : SessionObject(e), ContainerGoal(e, ag)
{
    for_each(ag->goals.begin(),ag->goals.end(),CloneV<Goal>(&goals));
}

AndGoal::~AndGoal(void)
{
    for_each(goals.begin(),goals.end(),Delete<Goal>());
    goals.clear();
}

Expression * AndGoal::clone(void) const
{
    return new AndGoal(engine, this);
}

void AndGoal::print(ostream * os, int indent) const
{
	string s(indent,' ');

	*os << s;
	if(isTimed()){
	    *os << "(";
	    time->print(os,0);
	    *os << " ";
	}
	if(!getPolarity())
		*os << "(not ";
	*os << "(and" << endl;
	for_each(goals.begin(),goals.end(),Print<Goal>(os,indent + 3));
	*os << s;
	if(!getPolarity())
		*os << ")"; 
	if(isTimed())
	    *os <<  "))" << endl;
	else
	    *os <<  ")" << endl;
}

void AndGoal::toxml(XmlWriter * writer) const{
    writer->startTag("and");

    if(!polarity)
	writer->addAttrib("polarity","negated");
    else 
	writer->addAttrib("polarity","affirmed");

    if(isTimed())
	time->toxml(writer);

    for_each(goals.begin(),goals.end(),ToXML<Goal,XmlWriter>(writer));

    writer->endTag();
}

UnifierTable * AndGoal::getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, pair<unsigned int, unsigned int> * protection) const
{
    assert(state != 0);
    UnifierTable * ret;
    UnifierTable * aux = new UnifierTable();
    UnifierTable * ret2;

    bool pol = true;
    // determine whether the conjunction is negated
    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
        pol = false;

    pair<unsigned int, unsigned int>  p;
    if(time) {
	p.first = time->evalStart(context,state);
	p.second = time->evalEnd(context,state);
	protection = &p;
    }

    if(context)
        aux->addUnifier(context->clone());

    // build the conjunction as written: the children are evaluated with their
    // own polarity (inheritPolarity = true), the negation of the whole is
    // applied afterwards (see below)
    for(goalcit i = getBegin(); i != getEnd(); i++) {
        ret = new UnifierTable();
        for(unifiercit j = aux->getUnifierBegin(); j != aux->getUnifierEnd(); j++) {
            ret2 = (*i)->getUnifiers(state,*j,true,protection);
            if(ret2 != 0){
                ret->addUnifiers(ret2);
                delete ret2;
            }
        }
        if(aux->isEmpty()) {
            if(i == getBegin()) {
                ret2 = (*i)->getUnifiers(state,0,true,protection);
                if(ret2 != 0){
                    ret->addUnifiers(ret2);
                    delete ret2;
                }
            }
            else {
                delete aux;
                aux = ret;
                ret = 0;
                break;
            }
        }
        delete aux;
        aux = ret;
        ret = 0;
    }

    if(pol)
        return aux;

    // Negated conjunction: (not (and a b)) is (or (not a) (not b)), i.e. the
    // negation holds when the conjunction has no unifier from this context.
    // Like the other negated goals (or, forall) it leaves no bindings behind:
    // one unifier, a copy of the context (a fresh one when there is none).
    bool holds = aux->isEmpty();
    delete aux;
    if(!holds)
        return 0;
    UnifierTable * neg = new UnifierTable();
    if(context)
        neg->addUnifier(context->clone());
    else
        neg->addUnifier(new Unifier(engine));
    return neg;
}

pkey AndGoal::getTermId(const char * name) const
{
    pkey result(-1,-1);
    goalcit i,e;
    e = getEnd();
    for(i = getBegin(); i != e; i++)
    {
        result = (*i)->getTermId(name);
        if(result.first != -1)
            return result;
    }
    if(isTimed())
	result = time->getTermId(name);
    return result;
}

bool AndGoal::hasTerm(int id) const
{
    if(find_if(goals.begin(),goals.end(),[id](const Goal * g){return g->hasTerm(id);}) != goals.end())
	return true;
    if(isTimed())
	return time->hasTerm(id);
    return false;
}

void AndGoal::renameVars(Unifier * u, VUndo * undo)
{
    goalcit i, e = goals.end();
    for(i=goals.begin();i!=e;i++)
	(*i)->renameVars(u,undo);
    if(isTimed())
	time->renameVars(u,undo);
}

bool AndGoal::isReachable(ostream * err, bool inheritPolarity) const
{
    bool pol = true,r=true;
    // determinar si el predicado est� negado
    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
        pol = false;

    goalcit i, e = goals.end();
    for(i=goals.begin();i!=e;i++){
	if(!(*i)->isReachable(err,pol))
	    r=false;
    }
    return r;
};

