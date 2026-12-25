#ifndef SORTGOAL
#define SORTGOAL

#include "core/lang/goals/goal.hh"
#include "core/common/parameterContainer.hh"
#include "core/unify/unifier.hh"

//Variable to control the printing
extern bool PRINTING_SORTGOAL;
extern bool PRINT_NUMBERTYPE;
extern bool PRINT_OBJECTTYPE;
extern bool PRINT_DEFINEDTYPES;

enum SortType {SASC,SDESC};
#define DEFAULT_CRITERIA SDESC
typedef vector<SortType> VCriteria;
typedef VCriteria::const_iterator criteriacit;
typedef VCriteria::iterator criteriait;

// function that performs the ordering between two unifiers,
// taking into account a variable
struct CriteriaF
{
    const VCriteria * f;
    const KeyList * par;
    Engine * engine;

    CriteriaF(Engine * e, const KeyList * par, const VCriteria * f) {
	this->engine = e;
	this->f = f;
	this->par = par;
    };

    // must return true if a goes before b
    // false otherwise
    bool operator()(Unifier * a, Unifier * b) const
    {
	criteriacit i = f->begin(), e = f->end();
	int s=0, r;
	pkey v,e1,e2;
	if(par){
	    s = par->size();
	}
	for(int c=0;c<s;i++,c++)
	{
	    // we take the parameter corresponding to us, the one we are
	    // using to sort.
	    try{
		v = (*par)[c];
		// look for its substitutions
		if(!a->getSubstitution(v.first,&e1) || !b->getSubstitution(v.first,&e2)) {
		    *engine->err() << "Runtime error (1): (sortby) Triying to compare an unbound var. " << endl;
		    return true;
		}	
		if(e1.first < -1 || e2.first < -1) {
		    *engine->err() << "Runtime error (2): (sortby) Triying to compare an unbound var." << endl;
		    return true;
		}
	    }catch(...){
		*engine->err() << "Runtime error (2): (sortby) Triying to compare an unbound var." << endl;
		return true;
	    }

	    // Use the default criterion (Ascending)
	    // it is a number
	    if(e1.first == -1) {
		if(e2.first == -1) {
		    if(e1.second != e2.second){
			if((*i) == SDESC) {
			    return (e1.second > e2.second);
			}
			else{
			    return (e1.second < e2.second);
			}
		    }
		}
		else {
		    *engine->err() << "Runtime error (1): (sortby) Triying to compare number with term." << endl;
		    return true;
		}
	    }
	    else {
		// it is a term, lexicographic ordering by default.
		if(e2.first == -1) {
		    *engine->err() << "Runtime error (2): (sortby) Triying to compare number with term." << endl;
		    return false;
		}
		else{
		    r =strcasecmp(engine->getTermTable()->getConstant(e1.first)->getName(),engine->getTermTable()->getConstant(e2.first)->getName());
		    if(r != 0){
			if((*i) == SDESC) {
			    return r > 0;
			}
			else
			    return r < 0;
		    }
		}
	    }
	}
	return true;
    };

};

class SortGoal: public Goal, public ParameterContainer
{
    public:
	explicit SortGoal(Engine * e = 0) : SessionObject(e), Goal(e), ParameterContainer(e) {goal=0;};
	SortGoal(Engine * e, const SortGoal* cg) : SessionObject(e), Goal(e, cg), ParameterContainer(e, cg), criteria(cg->criteria) {
	    if(cg->goal) 
		goal = (Goal *)cg->goal->clone(); 
	    else goal=0;
	};

	virtual ~SortGoal(void) 
	{
	    delete goal;
	};

	virtual bool isSortGoal(void) const {return true;};
	inline void setGoal(Goal * g) {goal=g;};
	inline const Goal * getGoal(void) {return goal;};
	inline void addCriteria(SortType c) {criteria.push_back(c);};
	inline const VCriteria * getCriteria(void) {return &criteria;};
	inline criteriacit getCriteriaBegin(void) {return criteria.begin();};
	inline criteriacit getCriteriaEnd(void) {return criteria.end();};

	virtual UnifierTable * getUnifiers(const State * state, const Unifier * context, bool inheritPolarity,  pair<unsigned int,unsigned int> * protection) const
	{
	    bool pol = true;
	    if((!getPolarity() || !inheritPolarity) && (!(!getPolarity() && !inheritPolarity)))
		pol = false;
	    UnifierTable * ut = goal->getUnifiers(state,context,pol,protection);

	    // sort the unifiers using the criterion given by the
	    // domain encoder
	    if(ut)
		stable_sort(ut->getUnifierBegin(),ut->getUnifierEnd(),CriteriaF(engine, &parameters,&criteria));
	    return ut;
	};

	virtual bool isReachable(ostream * err, bool pol) const
	{
	    bool p = true;
	    if((!getPolarity() || !pol) && (!(!getPolarity() && !pol)))
		p = false;
	    return goal->isReachable(err,p);
	};

	virtual void renameVars(Unifier* u , VUndo * vr)
	{
	    varRenaming(u,vr);
	    goal->renameVars(u,vr);
	};

	virtual pkey getTermId(const char* n) const
	{
	    keylistcit i = searchTermName(n);
	    if(i != parameters.end())
		return (*i);
	    return goal->getTermId(n);
	};

	virtual bool hasTerm(int i) const
	{
	    if(searchTermId(i) != parameters.end())
		return true;
	    if(goal->hasTerm(i))
		return true;
	    return false;
	};

	virtual void setVar(int pos, pkey &newval)
	{
	    setParameter(pos,newval);
	};

	virtual void print(ostream* out, int ind) const
	{
	    bool PRINT_NUMBERTYPE2, PRINT_OBJECTTYPE2, PRINT_DEFINEDTYPES2;

	    PRINTING_SORTGOAL = true;
	    string s(ind,' ');
	    *out << s << "(:sortby" << endl;

	    //Save the old values
	    PRINT_NUMBERTYPE2 = PRINT_NUMBERTYPE;
	    PRINT_OBJECTTYPE2 = PRINT_OBJECTTYPE;
	    PRINT_DEFINEDTYPES2 = PRINT_DEFINEDTYPES;

	    //Set the new values
	    PRINT_NUMBERTYPE = false;
	    PRINT_OBJECTTYPE = false;
	    PRINT_DEFINEDTYPES = false;

	    int c = 0;
	    assert(criteria.size() == parameters.size());
	    criteriacit i, e = criteria.end();
	    for(i=criteria.begin();i!=e;i++,c++){
		engine->getTermTable()->print(parameters[c],out,ind+NINDENT);

		if((*i) == SASC)
		    *out << " :asc" << endl;
		else 
		    *out << " :desc" << endl;
	    }

	    //Restore the previous values
	    PRINT_NUMBERTYPE = PRINT_NUMBERTYPE2;
	    PRINT_OBJECTTYPE = PRINT_OBJECTTYPE2;
	    PRINT_DEFINEDTYPES = PRINT_DEFINEDTYPES2;

	    goal->print(out,ind+NINDENT);
	    *out << endl << s <<  ")";
	    PRINTING_SORTGOAL = false;
	};

	virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

	virtual void toxml(XmlWriter * writer) const
	{
	    writer->startTag("sort");
	    criteriacit i, e = criteria.end();
	    int c=0;
	    for(i=criteria.begin();i!=e;i++,c++){
		writer->startTag("by")
		    ->addAttrib("variable",engine->getTermTable()->getVariable(parameters[c])->getName());
		if((*i) == SASC)
		    writer->addAttrib("order","asc");
		else
		    writer->addAttrib("order","desc");
		writer->endTag();
	    }
	    goal->toxml(writer);
	    writer->endTag();
	};

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

	virtual Expression* clone() const
	{
	    return (Expression *) new SortGoal(engine, this);
	};

    protected:
	Goal * goal;
	VCriteria  criteria;
};
#endif
