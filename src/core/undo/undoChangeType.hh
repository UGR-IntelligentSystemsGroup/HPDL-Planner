#ifndef UNDOCHANGETYPE_HH
#define UNDOCHANGETYPE_HH
#include <vector>
#include "core/undo/undoElement.hh"
#include "core/common/type.hh"
#include "core/common/constants.hh"

using namespace std;

class TypeChangeable
{
    public:
	virtual ~TypeChangeable() {};
	virtual vctype * getTypeRef(void)=0;
};

/**
 * Esta clase trata de almacenar la informaci�n necesaria para
 * poder deshacer los cambios realizados sobre los tipos de un
 * determinado objeto.
 */
class UndoChangeType: public UndoElement 
{
    public:
        vctype types;
        TypeChangeable * target;

        virtual void undo(void) 
        {
            vctype * ref = target->getTypeRef();
	    ref->clear();
            for_each(types.begin(),types.end(),AddV<Type>(ref));
        };

        UndoChangeType(Engine * e, TypeChangeable * target) : SessionObject(e) {this->target= target;};

        UndoChangeType(Engine * e, TypeChangeable * target, const vctype * v) : SessionObject(e), types(*v) {this->target= target;};

        virtual ~UndoChangeType(void) {types.clear();};

        virtual void setTarget(void * t) {target = (TypeChangeable *)t;};

        virtual void * getTarget(void) const {return target;};

        virtual void print(ostream * os) const
        {
	    typecit i, e;
	    *os << "[" << target << " ";
	    e = types.end();
	    for(i = types.begin(); i!= e; i++) 
	    {
		*os << (*i)->getName() << " ";
	    }
	    *os << "]" ;
        }

	virtual bool isUndoTypeValue(void) const {return true;};

	virtual UndoElement * clone(void) const {return new UndoChangeType(engine, target,&types);};

	virtual void toxml(XmlWriter * writer) const{
	    writer->startTag("changeType")
		->endTag();
	};
};

#endif
