#ifndef UNDOCHANGEPRODUCER
#define UNDOCHANGEPRODUCER

#include "core/undo/undoElement.hh"
#include "core/lang/literal.hh"
#include "core/htn/primitivetask.hh"

using namespace std;

/**
 * When we introduce literals into the state as a product of the application
 * of some effect, it may happen that two tasks provide
 * the same literal. In that case the last producing task will mark the
 * literal as produced by it. When coming back by backtracking the old value must be
 * recovered.
 * This class is in charge of undoing those changes.
 */
class UndoChangeProducer: public UndoElement
{
    public:
	/**
	 * Class constructor.
	 * @param l The literal affected by the changes.
	 * @param op Producer the literal had before establishing a new one.
	 */
	UndoChangeProducer(Engine * e, Literal * l, const PrimitiveTask * op) : SessionObject(e) {lit=l; oldProducer = op;};

	/**
	 * Prints to the given stream. Useful for debugging.
	 * @param os the stream we will print to.
	 */
	virtual void print(ostream * os) const
	{
	    *os << lit->getName() << " was produced by: ";
	    if(oldProducer)
		*os << oldProducer->getName();
	    else
		*os << "initial state";
	};

	/**
	 * Restores the literal's producer to its old value.
	 */
	virtual void undo(void)
	{
	    lit->setProducer(oldProducer);
	};

	/**
	 * To be able to do type castings.
	 */
	virtual bool isUndoChangeProducer(void) const {return true;};

	/** 
	 * Class destructor
	 */
	virtual ~UndoChangeProducer(void) {};

	virtual UndoElement * clone(void) const {return new UndoChangeProducer(engine, lit,oldProducer);};

	virtual void toxml(XmlWriter * writer) const{
	    writer->startTag("produced_by");
	    if(oldProducer)
		writer->addAttrib("name",oldProducer->getName());
	    else
		writer->addAttrib("name","init");
	    writer->endTag();
	};

    private:
	/** Literal affected by the changes */
	Literal * lit;
	/** Its former producer */
	const PrimitiveTask * oldProducer;
};
#endif
