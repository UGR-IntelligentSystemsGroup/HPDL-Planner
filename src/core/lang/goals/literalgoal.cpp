#include "core/lang/literal.hh"
#include "core/lang/goals/goal.hh"
#include <sstream>
#include "core/planner/state.hh"
#include "core/common/constants.hh"
#include "core/domain/domain.hh"
#include "input/papi.hh"
#include "core/domain/problem.hh"
#include "core/lang/effects/literaleffect.hh"
#include "core/lang/goals/literalgoal.hh"
#include "core/planner/plan.hh"

int mCounter=0;

    LiteralGoal::LiteralGoal(Engine * e, int id, int mid, bool p)
: SessionObject(e), Goal(e), Literal(e, id,mid)
{
    polarity = p;
}

    LiteralGoal::LiteralGoal(Engine * e, int id, int mid, const KeyList * param, bool p)
: SessionObject(e), Goal(e), Literal(e, id,mid,param)
{
    polarity = p;
}

    LiteralGoal::LiteralGoal(Engine * e, const LiteralGoal * other) 
: SessionObject(e), Goal(e, other), Literal(e, other)
{
    polarity = other->polarity;
};

Expression *LiteralGoal::clone(void) const
{
    return new LiteralGoal(engine, this);
}

void LiteralGoal::print(ostream * os, int indent) const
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
    headerPrint(os);
    if(!getPolarity())
        *os << ")";
    if(isTimed())
        *os << ")";
}

void LiteralGoal::toxml(XmlWriter * writer) const{
    writer->startTag("predicate")
        ->addAttrib("name",getName());

    if(!polarity)
        writer->addAttrib("polarity","negated");
    else 
        writer->addAttrib("polarity","affirmed");

    if(isTimed())
        time->toxml(writer);

    for_each(parameters.begin(),parameters.end(),ToXMLKey(writer, engine));

    writer->endTag();
};

UnifierTable * LiteralGoal::getUnifiers(const State * state, const Unifier * context, bool inheritPolarity, Protection * protection) const {
    // state literals that match my name
    ISTable_range  r = state->getRange(getId());
    // domain axioms that match my name
    AxiomTableRange ra = engine->getDomain()->getAxiomRange(getId());

    UnifierTable * ut = 0, * ut2=0;
    Unifier * u = 0, * aux=0;
    iscit i, e;
    axiomtablecit ba, ea;

    bool pol = true;
    // determine whether the predicate is negated
    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
        pol = false;

    Protection  p;
    if(time) {
        p.first = time->evalStart(context,state);
        p.second = time->evalEnd(context,state);
        protection = &p;
    }

    // It is affirmed
    if(pol) {
        ut = new UnifierTable();
        e = r.second;
        for(i = r.first; i != e; i++) {
            if((*i).second->getPol()){
                if(!u) {
                    if(context)
                        u = context->clone();
                    else
                        u = new Unifier(engine);
                }
                if(unify(getParameters(),(*i).second->getParameters(),u)) {

                    // register the causal link
                    u->createCLTable();
                    Causal * c = new Causal((LiteralEffect *)(*i).second,protection);
                    if(c->isNormalLink())
                        c->setTime(((LiteralEffect *)(*i).second)->evalTime());
                    u->addCL(c);

                    ut->addUnifier(u);
                    mCounter++;
                    u = 0;
                }
            }
        }
        if(u){
            delete u;
            u=0;
        }
        // we traverse the different domain axioms
        ea = ra.second;
        for(ba = ra.first; ba!= ea; ba++){
            // we have a unification with one of the axioms.
            // We test its truth
            if(unify(engine, getParameters(),(*ba).second->getParameters())){
                // we force the substitution of the free variables,
                // of the axiom
                // by those of the literal
                bool valid = true;
                u = new Unifier(engine);
                const KeyList * par = (*ba).second->getParameters();
                int s = (int) parameters.size();
                pkey pk, pk2;
                for(int i =0; i< s && valid; i++){
                    if(engine->getTermTable()->isConstant(parameters[i]) || engine->getTermTable()->isNumber(parameters[i])){
                        if(u->getSubstitution(((*par)[i]).first,&pk2)){
                            if(parameters[i].first != pk2.first || parameters[i].second != pk2.second){
                                valid = false;
                            }
                        }
                        else
                            u->addSubstitution(((*par)[i]).first,parameters[i]);
                    }
                    else if(context) {
                        if(context->getSubstitution(parameters[i].first,&pk)) {
                            if(u->getSubstitution(((*par)[i]).first,&pk2)){
                                if(pk.first != pk2.first || pk2.second != pk.second){
                                    valid = false;
                                }
                            }
                            else {
                                u->addSubstitution(((*par)[i]).first,pk);
                            }
                        }
                    }
                }
                if(valid){
                    ut2 = (((*ba).second)->test(state,u,true,protection));
                    // we add the unifications that have taken place
                    // if there are any.
                    if(ut2) {
                        unifierit ite, itend;
                        itend = ut2->getUnifierEnd();
                        for(ite = ut2->getUnifierBegin(); ite != itend; ite++) {
                            if(context) {
                                aux = context->clone();
                            }
                            else {
                                aux = new Unifier(engine);
                            }
                            for(int i =0; i< (int)parameters.size(); i++){
                                if(engine->getTermTable()->isVariable(parameters[i])){
                                    pkey pk;
                                    if(!aux->getSubstitution(parameters[i].first,&pk)){
                                        if((*ite)->getSubstitution((*par)[i].first,&pk)) 
                                            aux->addSubstitution(parameters[i].first,pk);
                                    }
                                }
                            }
                            aux->addCLTable((*ite));
                            ut->addUnifier(aux);
                        }
                        delete ut2;
                        ut2=0;
                    }
                    delete u;
                    u=0;
                }
                else {
                    delete u;
                    u=0;
                }
            }
        }
    }
    // It is negated
    else {
        ut = new UnifierTable();

        if(context)
            aux = context->clone();
        else
            aux = new Unifier(engine);

        e = r.second;
        for(i = r.first; i != e; i++){
            if(!u) {
                if(context) {
                    u = context->clone();
                }
                else {
                    u = new Unifier(engine);
                }
            }
            if(unify(getParameters(),(*i).second->getParameters(),u)) {
                delete u;
                u = 0;
                if(!(*i).second->getPol())
                {
                    aux->createCLTable();
                    // A causal link with the negated literal is added
                    Causal * c = new Causal((LiteralEffect *)(*i).second,protection);
                    if(c->isNormalLink())
                        c->setTime(((LiteralEffect *)(*i).second)->evalTime());
                    aux->addCL(c);
                    mCounter++;
                }
                else {
                    // if there is something that unifies non-negated
                    // we fail
                    delete aux;
                    delete ut;
                    return 0;
                }
            }
        }
        if(u){
            delete u;
            u=0;
        }

        // we traverse the different domain axioms
        ea = ra.second;
        for(ba = ra.first; ba!= ea; ba++){
            // we have a unification with one of the axioms.
            // We test its truth
            bool unificaciones = false;
            if(unify(engine, getParameters(),(*ba).second->getParameters())){
                // we force the substitution of the free variables,
                // of the axiom
                // by those of the literal
                unificaciones = true;
                u = new Unifier(engine);
                int s = (int)parameters.size();
                const KeyList * par = (*ba).second->getParameters();
                bool valid = true;
                pkey pk,pk2;
                for(int i =0; i<s && valid; i++){
                    if(engine->getTermTable()->isConstant(parameters[i]) || engine->getTermTable()->isNumber(parameters[i])){
                        if(u->getSubstitution(((*par)[i]).first,&pk2)){
                            if(parameters[i].first != pk2.first || pk2.second != parameters[i].second) {
                                valid = false;
                            }
                        }
                        else {
                            u->addSubstitution(((*par)[i]).first,parameters[i]);
                        }
                    }
                    else if(context) {
                        if(context->getSubstitution(parameters[i].first,&pk)) { 
                            if(u->getSubstitution(((*par)[i]).first,&pk2)){
                                if(pk.first != pk2.first || pk2.second != pk.second) {
                                    valid = false;
                                }
                            }
                            else {
                                u->addSubstitution(((*par)[i]).first,pk);
                            }
                        }
                    }
                }
                if(valid) {
                    // we test the truth of the axiom
                    ut2 = (((*ba).second)->test(state,u,true,protection));
                    if(ut2) {
                        // there are unifications, the negation is false
                        delete u;
                        u = 0;
                        delete ut2;
                        ut2=0;
                        return 0;
                    }
                    else{
                        delete u;
                        u=0;
                    }
                }
                else {
                    // there is no unification with the axiom because the parameters do not match
                    delete u;
                    u=0;
                }
            }
            if (unificaciones){
                // there is no unification, therefore the negation is true.
                if(u) {
                    delete u;
                }
                if(context) {
                    aux = context->clone();
                }
                else {
                    aux = new Unifier(engine);
                }
                ut->addUnifier(aux);
                return ut;
            }
        }

        if(u){
            delete u;
            u=0;
        }
        if(!aux->getCLTable() || aux->getCLTable()->empty()){
            // A unification has been made with a negated predicate of the
            // initial state, that predicate does not exist, so I cannot make
            // a causal link with it. To solve it I add at run
            // time a new negated literal to the initial state.
            // But only if it has no free variables
            // THIS IS A SIDE EFFECT !!
            if(!hasVariables()){
                LiteralEffect * le = new LiteralEffect(engine, getId(),getMetaId(),getParameters(),false);
                engine->getCurrentPlan()->addToState(le);
                aux->createCLTable();
                Causal * c = new Causal(le,protection);
                if(c->isNormalLink())
                    c->setTime(-1);
                aux->addCL(c);
            }
        }
        ut->addUnifier(aux);


    }

    return ut; 
}

pkey LiteralGoal::getTermId(const char * name) const
{
    pkey ret;
    ret = getTermIdL(name);
    if(ret.first == -1 && isTimed())
        return time->getTermId(name);
    return ret;

}

bool LiteralGoal::hasTerm(int id) const
{
    if(searchTermId(id) != parameters.end())
        return true;
    if(isTimed() && time->hasTerm(id))
        return true;
    return false;
}

void LiteralGoal::renameVars(Unifier * u, VUndo * undo)
{
    varRenaming(u,undo);
    if(isTimed())
        time->renameVars(u,undo);
}

bool LiteralGoal::isReachable(ostream * err, bool inheritPolarity) const
{
    // state literals that match my name
    ISTable_range  r = engine->getProblem()->getInitialState()->getRange(getId());
    // domain axioms that match my name
    AxiomTableRange ra = engine->getDomain()->getAxiomRange(getId());

    iscit i, e;
    axiomtablecit ba, ea;

    bool pol = true;
    // determine whether the predicate is negated
    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
        pol = false;

    if(pol){
        e = r.second;
        for(i = r.first; i != e; i++) {
            if((*i).second->getPol())
                if(unify(engine, getParameters(),(*i).second->getParameters()))
                    return true;
        }

        // we traverse the different domain axioms
        ea = ra.second;
        for(ba = ra.first; ba!= ea; ba++){
            // we have a unification with one of the axioms.
            // We test its truth
            if(unify(engine, getParameters(),(*ba).second->getParameters()))
                return true;
        }

        // test with the domain tasks.
        tasktablecit i, e = engine->getDomain()->getEndTask();
        for(i = engine->getDomain()->getBeginTask(); i != e; i++)
            if((*i).second->provides(this))
                return true;

        *err << "Warning Literal: ";
        print(err,0);
        *err << " may be not reachable, defined near or in: ";
        *err << "[" << engine->getAPI()->files[engine->getDomain()->metainfo[getMetaId()]->fileid] << "]";
        *err << ":" << engine->getDomain()->metainfo[getMetaId()]->linenumber << endl;
        return false;
    }
    return true;
};

