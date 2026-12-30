#include "core/lang/goals/implyGoal.hh"
#include "core/domain/problem.hh"
#include "input/papi.hh"

ImplyGoal::ImplyGoal(Engine * e, const ImplyGoal * o) 
    : SessionObject(e), Goal(e, o) 
{
    if(o->condition)
	condition = (Goal *) o->condition->clone(); 
    else
	condition =0;
    if(o->goal)
	goal = (Goal *) o->goal->clone();
    else
	goal = 0;
};

void ImplyGoal::renameVars(Unifier* u, VUndo* undo)
{
    if(condition)
	condition->renameVars(u,undo);
    if(goal)
	goal->renameVars(u,undo);
    if(isTimed())
	time->renameVars(u,undo);
};

pkey ImplyGoal::getTermId(const char* n) const
{
    pkey ret(-1,0);

    if(condition)
	ret = condition->getTermId(n);
    if(ret.first != -1)
	return ret;
    else if(goal)
	ret = goal->getTermId(n);
    if(ret.first != -1)
	return ret;
    else if(isTimed())
	ret = time->getTermId(n);
	
    return ret;
};

bool ImplyGoal::hasTerm(int id) const
{
    if(condition && condition->hasTerm(id))
	return true;
    else if(goal && goal->hasTerm(id))
	return true;
    else if(isTimed() && time->hasTerm(id))
	return true;
    return false; 
};

void ImplyGoal::print(ostream* out, int nindent) const
{
    string s(nindent,' ');
    *out << s;
    if(isTimed()){
	*out << "(";
	time->print(out,0);
	*out << " ";
    }
    if(!getPolarity())
	*out << "(not ";
    *out << "(imply" << endl;
    if(condition)
	condition->print(out,nindent + NINDENT);
    else
	*out << s << "()";
    *out  << endl;

    if(goal)
	goal->print(out,nindent + NINDENT);
    else
	*out << s << "()" ;
    *out << endl;

    if(!getPolarity())
	*out << s << ")";
    if(isTimed())
	*out << s << "))" << endl;
    else
	*out << s << ")" << endl;
};

void ImplyGoal::toxml(XmlWriter * writer) const{
    writer->startTag("imply");

    if(!polarity)
	writer->addAttrib("polarity","negated");
    else 
	writer->addAttrib("polarity","affirmed");

    if(isTimed())
	time->toxml(writer);
    if(condition)
	condition->toxml(writer);
    if(goal)
	goal->toxml(writer);
    writer->endTag();
};

Expression* ImplyGoal::clone(void) const
{
    return new ImplyGoal(engine, this);
};

UnifierTable* ImplyGoal::getUnifiers(const State* state, const Unifier* u, bool polarity, Protection * protection) const
{
    bool pol = true;
    // determine whether the predicate is negated
    if((!getPolarity() || !polarity) && (!(!getPolarity() && !polarity)))
        pol = false;

    Protection  p;
    if(time){
	p.first = time->evalStart(u,state);
	p.second = time->evalEnd(u,state);
	protection = &p;
    }

    if(pol)
    {
	// The only condition under which the imply fails
	// is when a holds and not b. That is what I check.
	Unifier * uf;
	if(u)
	    uf= u->clone();
	else
	    uf = new Unifier(engine);

	// check whether the antecedent is true
	UnifierTable * ret=0;
	if(condition)
	    ret = condition->getUnifiers(state,u,true,protection);

	// When the antecedent is true the consequent
	// must also be true.
	if(ret && !ret->isEmpty()){
	    if(goal){
		UnifierTable * aux;
		unifiercit j, e = ret->getUnifierEnd();
		for(j = ret->getUnifierBegin(); j != e; j++)
		{
		    aux = goal->getUnifiers(state,*j,true,protection);
		    if(aux == 0 || aux->isEmpty()){
			// this is a failure, we have a false consequent
			// with a true antecedent.
			// a and not b
			delete aux;
			delete ret;
			delete uf;
			return 0;
		    }
		    uf->addCLTable((*j));
		    unifiercit k , ke = aux->getUnifierEnd();
		    for(k=aux->getUnifierBegin();k!=ke;k++)
			uf->addCLTable((*k));
		    delete aux;
		}
		delete ret;
	    }
	}
	ret = new UnifierTable();
	ret->addUnifier(uf);
	return ret; 
    }
    else {
	// Negated implication: (not (imply a b)) is (and a (not b)), so the
	// antecedent has to hold and the consequent must fail under the same
	// bindings. As every negated goal it introduces no bindings: the
	// result is a copy of the context.
	UnifierTable * ret = 0;
	if(condition)
	    ret = condition->getUnifiers(state,u,true,protection);

	if(!ret || ret->isEmpty()){
	    if(ret)
		delete ret;
	    return 0;
	}

	bool holds = goal == 0;
	if(!holds){
	    unifiercit j, e = ret->getUnifierEnd();
	    for(j = ret->getUnifierBegin(); j != e; j++){
		UnifierTable * aux = goal->getUnifiers(state,*j,true,protection);
		bool consequent = aux != 0 && !aux->isEmpty();
		if(aux)
		    delete aux;
		if(!consequent){
		    holds = true;
		    break;
		}
	    }
	}
	delete ret;
	if(!holds)
	    return 0;

	Unifier * uf;
	if(u)
	    uf = u->clone();
	else
	    uf = new Unifier(engine);
	ret = new UnifierTable();
	ret->addUnifier(uf);
	return ret;
    }
    return 0;
};

bool ImplyGoal::isReachable(ostream* err, bool p) const
{
    bool pol = true,r=true;
    // determine whether the predicate is negated
    if((!getPolarity() || !p) && (!(!getPolarity() && !p)))
        pol = false;

    if(condition)
	r = (r && condition->isReachable(err,pol));
    if(goal)
	r = (r && goal->isReachable(err,pol));

    return r;
};

