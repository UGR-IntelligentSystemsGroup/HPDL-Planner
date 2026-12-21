#include "hpdl/common/parameterContainer.hh"
#include "hpdl/undo/undoChangeValue.hh"
#include "hpdl/unify/unifier.hh"
#include "hpdl/common/termTable.hh"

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

    //cerr << "==================================================================" << endl;
    // si hay una variable que nos referencia eliminar dicha referencia
    keylistit i, e = parameters.end();
    for(i=parameters.begin() ;i!= e;i++) {
	if((*i).first < -1) {
	    engine->getTermTable()->getVariable((*i))->removeReference(this);
	    //cerr << "(ee)";
	    //engine->getTermTable()->getVariable(*i)->print(&cerr);
	    //cerr << " ";
	}
    }
    //cerr << "Erased: " << this << endl;
    //cerr << "==================================================================" << endl;
    //cerr << "==================================================================" << endl;
};

void ParameterContainer::varRenaming(Unifier *u, VUndo * undo){
    int pos = 0;
    keylistit i,e;
    pkey p;

    e = parameters.end();
    for(i=parameters.begin() ;i!= e;i++, pos++){
        if((*i).first < -1){
	    // si queremos guardar informaci�n para posteriormente
	    // deshacer los cambios provocados por el renaming
            if(u->getSubstitution((*i).first,&p)){
		if(undo) 
		    undo->push_back(new UndoChangeValue(engine, this,pos,(*i),p));
		(*i) = p;
		if((*i).first < -1)
		    engine->getTermTable()->getVariable(*i)->addReference(new UndoChangeValue(engine, this,pos,*i,*i));
	    }
            else
            {
                //se crea una nueva entrada en la tabla de t�rminos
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
   
