#include "core/lang/effects/wheneffect.hh"
#include <sstream>
#include "core/undo/undoElement.hh"

WhenEffect::WhenEffect(Engine * e, const WhenEffect *eff)
    : SessionObject(e), Effect(e, eff)
{
    if(eff->goal)
	goal = (Goal *) eff->goal->clone();
    effect = (Effect *) eff->effect->clone();
}

WhenEffect::WhenEffect(Engine * e, Goal *g, Effect *eff)
    : SessionObject(e), Effect(e)
{
  goal = g;
  effect = eff;
}

WhenEffect::~WhenEffect()
{
    if(goal)
	delete goal;
    delete effect;
}

Expression * WhenEffect::clone(void) const
{
  return new WhenEffect(engine, this);
}

void WhenEffect::print(ostream * os, int nindent) const
{
  string sind(nindent,' ');

  *os << sind << "(when " << endl;
  if(goal)
      goal->print(os,nindent + NINDENT);
  else
      *os << sind << "    ()";
  *os << endl;
  effect->print(os,nindent + NINDENT);
  *os << endl << sind << ")";
};

void WhenEffect::toxml(XmlWriter * writer) const{
    writer->startTag("when");
    if(goal)
	goal->toxml(writer);

    effect->toxml(writer);
    writer->endTag();
};

pkey WhenEffect::getTermId(const char * name) const
{
    pkey ret = effect->getTermId(name);
    if(ret.first != 1 || !goal)
	return ret;
    else 
	return goal->getTermId(name);
};

bool WhenEffect::hasTerm(int id) const
{
    if(goal)
	if(goal->hasTerm(id))
	    return true;
    return effect->hasTerm(id);
}

void WhenEffect::renameVars(Unifier * u, VUndo * undo)
{
    if(goal)
	goal->renameVars(u,undo);
    effect->renameVars(u,undo);
}

bool WhenEffect::provides(const Literal* l) const
{
    return effect->provides(l);
}

bool WhenEffect::apply(State *sta, VUndo * undo, Unifier * uf)
{
  bool ret=true;;
  // If the goal exists, we obtain all the instantiations that satisfy it
  if (goal) {
      UnifierTable * v;
      Unifier c(engine);
      unifierit i,e;

      v = goal->getUnifiers(sta, &c,true,0);
      if(v) {
	  // In v we have all the Unifiers obtained (all the possible unifications)
	  // We apply the effect for each one of them
	  e=v->getUnifierEnd();
	  VUndo vu;
	  for (i=v->getUnifierBegin(); i != e && ret; i++) {
	      // perform the unification
	      (*i)->apply(&vu);
	      // registry of the causal links needed to reach the goal
	      if(uf)
		  uf->addCLTable((*i));
	      // apply the effect
	      ret = effect->apply(sta,undo,uf);
	      // restore to before the unification
	      for_each(vu.begin(),vu.end(),[](UndoElement * u){u->undo();});
	      // clear the vector
	      vu.clear();
	  }
      delete v;
      }
  }
  else
      return effect->apply(sta,undo,uf);
  return ret;
}
