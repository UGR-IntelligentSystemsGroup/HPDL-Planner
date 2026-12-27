#include "core/unify/unify.hh"
#include "core/unify/unifier.hh"
#include "input/papi.hh"
#include "core/common/variablesymbol.hh"
#include "core/common/constantsymbol.hh"
#include "core/domain/domain.hh"
#include "core/common/header.hh"

struct SubTypeOf
{
    SubTypeOf(Engine * e, const Type * super) {this->engine = e; this->super = super;};

    Engine * engine;
    const Type * super;

    bool operator()(const Type * t) const
    {
        return engine->getDomain()->isSubType(t->getId(),super->getId());
    };
};

bool IsANumber(Engine * engine, const Term * t){
    const Type * super  = engine->getDomain()->getType(0);
    if(t->isObjectType() || (find_if(t->getBeginType(),t->getEndType(),SubTypeOf(engine, super))!= t->getEndType()))
        return true;
    return false;
};

struct EqualTerm {
    Engine * engine;
    EqualTerm(Engine * e) {engine = e;};
    bool operator()(pkey k1, pkey k2) const {
        const vector<Type *> * t1, * t2;


        if(k1.first == k2.first)
            if(k1.second == k2.second)
                return true;

        if(k1.first >= 0 && k2.first >= 0){
            if(k1.first == k2.first){
                return true;
            }
            else {
                return false;
            }
        }

        // it is a number
        if(k1.first == -1){
            if(k2.first < -1){
                if(IsANumber(engine, engine->getTermTable()->variables[-k2.first -2])){
                    return true;
                }
                else if(engine->getTermTable()->variables[-k2.first -2]->isObjectType()){
                    return true;
                }
            }
            return false;
        }

        if(k1.first <= -2)
            t1 = engine->getTermTable()->variables[-k1.first -2]->getTypes();
        else
            t1 = engine->getTermTable()->constants[k1.first]->getTypes();

        if(k2.first == -1){
            if(k1.first < -1){
                if(t1->empty() || engine->getTermTable()->variables[-k1.first -2]->hasTypeId(0)){
                    return true;
                }
            }
            return false;
        }

        if(k2.first <= -2)
            t2 = engine->getTermTable()->variables[-k2.first -2]->getTypes();
        else
            t2 = engine->getTermTable()->constants[k2.first]->getTypes();

        if(t2->empty())
            return true;

        typecit i,e,ee;
        e = t2->end();
        i = t2->begin();
        ee  = t1->end();
        while(i != e)
        {
            if(find_if(t1->begin(),t1->end(),SubTypeOf(engine, (*i))) != ee)
                return true;
            i++;
        }

        return false;
    };

    bool operator()(Term * k1, pkey k2) const
    {
        const vector<Type *> * t1, * t2;

        if(k2.first == -1) {
            if(k1->isConstant() && k2.second == atof(k1->getName())) {
                return true;
            }
            else {
                return false;
            }
        }

        if(k1->getId() >= 0 && k2.first >= 0) {
            return k1->getId() == k2.first;
        }

        t1 = k1->getTypes();

        if(k2.first <= -2) {
            t2 = engine->getTermTable()->variables[-k2.first -2]->getTypes();
        }
        else {
            t2 = engine->getTermTable()->constants[k2.first]->getTypes();
        }


        typecit i,e,ee;
        e = t2->end();
        i = t2->begin();
        ee  = t1->end();
        while(i != e) {
            if(find_if(t1->begin(),t1->end(),SubTypeOf(engine, (*i))) != ee) {
                return true;
            }
            i++;
        }

        return false;
    };
};

struct EqualTerm2
{
    Unifier * u;
    Engine * engine;

    EqualTerm2(Unifier * u) {this->u = u; this->engine = u->getEngine();};

    // Careful: this operator will not unify if a variable is found in k2, even though
    // a correct unification may exist.
    bool operator()(pkey k1, pkey k2) 
    {

        // check whether there is a previous substitution of k1 in the
        // unifications
        if(k1.first < -1){
            u->getSubstitution(k1.first,&k1);
        }

        if(k1.first >= 0){
            // the first term is a constant
            // it can only unify with another constant
            if(k1.first == k2.first)
                return true;
            else
                return false;
        }
        else if(k1.first == -1) {
            // the first element is a number
            // it will only unify with another number
            if((k2.first == -1) && (k1.second == k2.second))
                return true;
            else
                return false;
        }
        else{
            VariableSymbol * v = engine->getTermTable()->getVariable(k1.first);
            if(k2.first == -1){
                // I can only unify if the variable I unify with is numeric.
                if(IsANumber(engine, v)){
                    u->addSubstitution(k1.first,k2);
                    return true;
                }
            }
            else {
                // it only unifies if the types of k2 fit in k1
                if(v->isObjectType()) {
                    u->addSubstitution(k1.first,k2);
                    return true;
                }
                else {
                    const vector<Type *> * t1 = v->getTypes();
                    const vector<Type *> * t2 = engine->getTermTable()->getConstant(k2.first)->getTypes();
                    typecit i, e = t1->end(), ee = t2->end();
                    for(i=t1->begin();i!=e;i++)
                        if(find_if(t2->begin(),ee,SubTypeOf(engine, (*i))) != ee){
                            u->addSubstitution(k1.first,k2);
                            return true;
                        }
                }
            }
        }
        return false;
    };
};

struct EqualTerm3
{
    Unifier * u;
    Engine * engine;

    EqualTerm3(Unifier * u) {this->u = u; this->engine = u->getEngine();};

    bool operator()(pkey k1, pkey k2) const {
        const vector<Type *> * t1, * t2;

        // if they are equal we are done
        if(k1.first == k2.first) {
            if(k1.first >= 0) {
                return true;
            }
            else if(k1.second == k2.second) {
                return true;
            }
        }

        if(k1.first <= -2) {
            t1 = engine->getTermTable()->variables[-k1.first -2]->getTypes();
        }
        else {
            return false;
        }

        // it is a number
        // the "number" type always has id 0
        if(k2.first == -1){
            if(k1.first < -1){
                if(IsANumber(engine, engine->getTermTable()->variables[-k1.first -2])){
                    u->addSubstitution(k1.first,k2);
                    return true;
                }
            }
            return false;
        }

        if(k2.first <= -2){
            // The second is a variable.
            // If there is a unification a type substitution will take place.
            t2 = engine->getTermTable()->variables[-k2.first -2]->getTypes();
            if(t2->empty())
            {
                // the element we touch of v2 is of type object.
                // Therefore it unifies with anything. 
                u->addSubstitution(k1.first,k2);
                if(!t1->empty())
                    u->addTSubstitution2(k2.first,t1);
                return true;
            }
            else if(!t1->empty())
            {
                // The elements we touch of v1 and v2 are typed 
                typecit i,e,ee,j;
                e = t2->end();
                i = t2->begin();
                ee  = t1->end();
                vector<Type *> * ts = new vector<Type *>;
                while(i != e)
                {
                    if((j=find_if(t1->begin(),t1->end(),SubTypeOf(engine, (*i)))) != ee)
                        if(find(ts->begin(),ts->end(),*j) == ts->end())
                            ts->push_back(*j);
                    i++;
                }
                if(ts->empty())
                {
                    delete ts;
                    return false;
                }
                else
                {
                    u->addSubstitution(k1.first,k2);
                    u->addTSubstitution(k2.first,ts);
                    return true;
                }
            }
            // any other case is equivalent to no unification
            return false;
        }
        else {
            // this is not true, but it is necessary for the
            // unification to work with the cases I want 
            // it to work with
            if(t1->empty()){
                u->addSubstitution(k1.first,k2);
                return true;
            }

            // the second is a constant
            t2 = engine->getTermTable()->constants[k2.first]->getTypes();

            typecit i,e,ee;
            e = t1->end();
            i = t1->begin();
            ee  = t2->end();
            while(i != e)
            {
                if(find_if(t2->begin(),ee,SubTypeOf(engine, (*i))) != ee){
                    u->addSubstitution(k1.first,k2);
                    return true;
                }
                i++;
            }

            return false;
        }
    };
};

struct EqualTerm4
{
    Unifier * u;
    Engine * engine;

    EqualTerm4(Unifier * u) {this->u = u; this->engine = u->getEngine();};

    bool operator()(pkey k1, pkey k2) const
    {
        const vector<Type *> * t1, * t2;


        // if they are equal we are done
        if(k1.first == k2.first) {
            if(k1.first >= 0) {
                return true;
	    }
            else if(k1.second == k2.second) {
                return true;
	    }
	}

        // The second is always a variable
        if(k2.first <= -2) {
            t2 = engine->getTermTable()->variables[-k2.first -2]->getTypes();
	}
        else {
            return false;
	}

        // it is a number
        // the "number" type always has id 0
        if(k1.first == -1){
            if(k2.first < -1){
                if(IsANumber(engine, engine->getTermTable()->variables[-k2.first -2])){
                    return true;
                }
            }
            return false;
        }

        if(k1.first <= -2){
            // The first is a variable.
            // If there is a unification there will be an intersection of types.
            t1 = engine->getTermTable()->variables[-k1.first -2]->getTypes();

            // both are of type object, there is unification
            if(t1->empty() && t2->empty())
                return true;

            if(t2->empty() || t1->empty())
            {
                // One of the two is of type object.
                // The intersection will be that of the types of the one that is not type object.
                if(!t2->empty())
                    u->addTSubstitution2(k1.first,t2);

                return true;
            }
            else 
            {

                // The elements we touch of v1 and v2 are typed 
                // We perform the intersection of those
                typecit i,e,ee,j;
                e = t2->end();
                i = t2->begin();
                ee  = t1->end();
                // If the types of both are equal we are done

                vector<Type* > * ts = new vector<Type *>;
                while(i != e)
                {
                    j = t1->begin();
                    while((j=find_if(j,ee,SubTypeOf(engine, (*i)))) != ee){
                        if(find(ts->begin(),ts->end(),*j) == ts->end()){
                            ts->push_back(*j);
                        }
                        j++;
                    }
                    i++;
                }
                e = t1->end();
                i = t1->begin();
                ee  = t2->end();
                while(i != e)
                {
                    j = t2->begin();
                    while((j=find_if(j,ee,SubTypeOf(engine, (*i)))) != ee){
                        if(find(ts->begin(),ts->end(),*j) == ts->end()){
                            ts->push_back(*j);
                        }
                        j++;
                    }
                    i++;
                }
                if(ts->empty())
                {
                    delete ts;
                    return false;
                }
                else
                {
                    typeit te = ts->end();
                    typeit ti = ts->begin();
                    i = t1->begin();
                    ee = t1->end();
                    while(i != ee){
                        const Type * target = *i;
                        if(find_if(ti,te,[target](const Type * t){return t->equal(target);}) == te)
                            break;
                        i++;
                    }
                    if(i == ee){
                        delete ts;
                        return true;
                    }
                    u->addTSubstitution(k1.first,ts);
                    return true;
                }
            }
        }
        else {
            // the first is a constant
            t1 = engine->getTermTable()->constants[k1.first]->getTypes();

            typecit i,e,ee;
            e = t2->end();
            i = t2->begin();
            if(e == i)
                return true;

            ee  = t1->end();
            while(i != e){
                if(find_if(t1->begin(),ee,SubTypeOf(engine, (*i))) != ee)
                    return true;
                i++;
            }

            return false;
        }
    };
};


bool unify(Engine * engine, const vector<pkey> * v1, const vector<pkey> * v2) {
    if(v1->size() != v2->size())
        return false;
    return equal(v1->begin(),v1->end(),v2->begin(),EqualTerm(engine));
};

bool unify(Engine * engine, const vector<Term *> * v1, const vector<pkey> * v2) {
    if(v1->size() != v2->size())
        return false;
    return equal(v1->begin(),v1->end(),v2->begin(),EqualTerm(engine));
};

bool unify(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u) {
    if(v1->size() != v2->size())
        return false;

    int os = u->size();
    if(equal(v1->begin(),v1->end(),v2->begin(),EqualTerm2(u))){
        return true;
    }
    else{
        u->erase(u->size() - os);
        return false;
    }
};

bool unify2(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u)
{
    if(v1->size() != v2->size())
        return false;
    if(!equal(v1->begin(),v1->end(),v2->begin(),EqualTerm3(u)))
        return false;
    return true;
};

bool unify3(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u) {
    if(v1->size() != v2->size()) {
        return false;
    }
    if(!equal(v1->begin(),v1->end(),v2->begin(),EqualTerm4(u))) {
        return false;
    }
    return true;
};


