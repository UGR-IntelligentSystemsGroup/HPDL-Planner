#include "core/common/parameterContainer.hh"
#include "core/undo/undoChangeValue.hh"
#include "core/unify/unifier.hh"
#include "core/common/termTable.hh"

ParameterContainer::ParameterContainer(Engine * e, const KeyList * v) 
    : SessionObject(e)
{
    parameters.insert(parameters.begin(),v->begin(),v->end());
};

ParameterContainer::ParameterContainer(Engine * e, const ParameterContainer * pc) 
    : SessionObject(e)
{
    parameters.insert(parameters.begin(),pc->parameters.begin(),pc->parameters.end());
};

ParameterContainer::~ParameterContainer(void)
{

    // if there is a variable referencing us, remove that reference
    keylistit i, e = parameters.end();
    for(i=parameters.begin() ;i!= e;i++) {
	if((*i).first < -1) {
	    engine->getTermTable()->getVariable((*i))->removeReference(this);
	}
    }
};

void ParameterContainer::varRenaming(Unifier *u, VUndo * undo){
    int pos = 0;
    keylistit i,e;
    pkey p;

    e = parameters.end();
    for(i=parameters.begin() ;i!= e;i++, pos++){
        if((*i).first < -1){
	    // if we want to keep information to later
	    // undo the changes caused by the renaming
            if(u->getSubstitution((*i).first,&p)){
		if(undo) 
		    undo->push_back(new UndoChangeValue(engine, this,pos,(*i),p));
		(*i) = p;
		if((*i).first < -1)
		    engine->getTermTable()->getVariable(*i)->addReference(new UndoChangeValue(engine, this,pos,*i,*i));
	    }
            else
            {
                //a new entry is created in the term table
                pkey nv = engine->getTermTable()->addVariable((VariableSymbol *) engine->getTermTable()->getVariable((*i))->clone());
		if(undo)
		    undo->push_back(new UndoChangeValue(engine, this,pos,(*i),nv));
                engine->getTermTable()->getVariable(nv)->addReference(new UndoChangeValue(engine, this,pos,nv,nv));
                u->addSubstitution((*i).first,nv);
                (*i) = nv; 
            }
        }
    }
};

void ParameterContainer::setVar(int pos, pkey &newval)
{
    setParameter(pos,newval);
}; 
   
