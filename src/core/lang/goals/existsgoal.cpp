#include "core/lang/goals/existsgoal.hh"
#include <sstream>
#include "core/common/variablesymbol.hh"
#include "core/common/header.hh"

ExistsGoal::ExistsGoal(Engine * e, Goal *g, bool pol)
    : SessionObject(e), Goal(e), ParameterContainer(e)
{
  goal = g;
  polarity = pol;
}

ExistsGoal::ExistsGoal(Engine * e, Goal *g, bool pol, const KeyList * p)
    : SessionObject(e), Goal(e), ParameterContainer(e, p)
{
  goal = g;
  polarity = pol;
}

ExistsGoal::ExistsGoal(Engine * e)
    : SessionObject(e), Goal(e), ParameterContainer(e)
{
    goal = 0;
}

ExistsGoal::ExistsGoal(Engine * e, const ExistsGoal * cp)
    : SessionObject(e), Goal(e, cp), ParameterContainer(e, cp)
{
    if(cp->goal)
	goal = (Goal *) cp->goal->clone();
    else
	goal =0;
}

Expression * ExistsGoal::clone(void) const
{
 return new ExistsGoal(engine, this);
}

void ExistsGoal::print(ostream * os, int indent) const
{
	string s(indent,' ');

	*os << s;
	if(isTimed()){
	    *os << "(";
	    time->print(os,0);
	    *os << " ";
	}
	if(!polarity)
		*os << "(not ";
	*os << "(exists (";
	for_each(parameters.begin(),parameters.end(),PrintKey(os, engine));
	*os << ") " << endl;
	goal->print(os,indent + NINDENT);
	*os << s << ")";
	if(!getPolarity())
		*os << ")";
	if(isTimed())
	    *os << ")";
}

void ExistsGoal::toxml(XmlWriter * writer) const{
    writer->startTag("exists");

    if(!polarity)
	writer->addAttrib("polarity","negated");
    else 
	writer->addAttrib("polarity","affirmed");

    if(isTimed())
	time->toxml(writer);

    for_each(parameters.begin(),parameters.end(),ToXMLKey(writer, engine));
    goal->toxml(writer);
    writer->endTag();
}

pkey ExistsGoal::getTermId(const char * name) const
{
    keylistcit pit;
    pkey k;
    pit = find_if(parameters.begin(),parameters.end(),HasName(name, engine));
    if(pit != parameters.end())
        return (*pit);

    k = goal->getTermId(name);
    if(k.first != -1)
	return k;
    if(isTimed())
	k = time->getTermId(name);
    return k;
}

bool ExistsGoal::hasTerm(int id) const
{
    if(find_if(parameters.begin(),parameters.end(),HasId(id)) != parameters.end())
        return true;

    if(goal->hasTerm(id))
	return true;
    if(isTimed())
	return time->hasTerm(id);
    return false;
}

void ExistsGoal::renameVars(Unifier * u, VUndo * undo)
{
    varRenaming(u,undo);
    goal->renameVars(u,undo);
    if(isTimed())
	time->renameVars(u,undo);
}

UnifierTable *ExistsGoal::getUnifiers(const State * sta, const Unifier *context, bool inheritPolarity, Protection * protection) const
{
    Unifier * aux;

    if(context){
	aux = context->clone();
    }
    else{
	aux = new Unifier(engine);
    }

    Protection  p;
    if(time){
	p.first = time->evalStart(context,sta);
	p.second = time->evalEnd(context,sta);
	protection = &p;
    }

    UnifierTable * ut = new UnifierTable();
    test(sta,aux,ut,inheritPolarity,protection,0);

    bool pol = true;
    // determinar mi polaridad
    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
        pol = false;

    delete aux;
    aux = 0;

    bool result = !ut->isEmpty();
    if(result && pol)
	return ut;
    delete ut;
    if(result && !pol)
	return 0;

    // (not (exists (?x) body)) holds when no binding of ?x satisfies the body
    // (same as ForallGoal negated): one unifier, the context unchanged.
    if(!result && !pol){
	Unifier * u = context ? context->clone() : new Unifier(engine);
	UnifierTable * ret = new UnifierTable();
	ret->addUnifier(u);
	return ret;
    }

    return 0;
};


void ExistsGoal::test(const State * sta, Unifier * context, UnifierTable * ut, bool inheritPolarity, Protection *  p, int pos) const{
    Unifier * nc;
    // Recursion stop condition
    if(pos >= (int) parameters.size())
    {
        UnifierTable * ret = goal->getUnifiers(sta,context,inheritPolarity,p);
	if(!ret || ret->isEmpty()){
	    if(ret)
		delete ret;
	    return;
	}
        else
        {
	    ut->addUnifiers(ret);
            delete ret;
            return;
        }
    }

    if(!engine->getTermTable()->isVariable(parameters[pos]))
	test(sta,context,ut,inheritPolarity,p,pos+1);
    else{
	// for the quantified variable that corresponds in the recursive call
	VariableSymbol * v = (VariableSymbol *) engine->getTermTable()->getVariable(parameters[pos]);

	// get all the constants that are of the type of the variable
	if(v->isObjectType())
	{
	    if(engine->getTermTable()->constants.empty())
		return;
	    constantTable::const_iterator j, je;
	    je = engine->getTermTable()->constants.end();
	    for(j = engine->getTermTable()->constants.begin(); j != je; j++){
		nc = context->clone();
		nc->addFSubstitution(v->getId(),make_pair((*j)->getId(),0));
		test(sta,nc,ut,inheritPolarity,p,pos+1);
		delete nc;
	    }
	}
	else
	{
	    typecit i,e;
	    vconstants::const_iterator j, je;

	    e = v->getEndType();
	    for(i = v->getBeginType();i != e; i++){
		if(!(*i)->emptyReferencedBy()){
		    je = (*i)->getReferencedEnd();
		    for(j = (*i)->getReferencedBegin(); j != je; j++){
			nc = context->clone();
			nc->addFSubstitution(v->getId(),make_pair((*j)->getId(),0));
			test(sta,nc,ut,inheritPolarity,p,pos+1);
			delete nc;
		    }
		}
	    }
	}
    }
}

