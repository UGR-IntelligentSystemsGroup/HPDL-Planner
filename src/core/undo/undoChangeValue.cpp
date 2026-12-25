#include "core/undo/undoChangeValue.hh"
#include "core/common/variablesymbol.hh"
#include "core/common/parameterContainer.hh"
#define ATEND INT_MAX

void UndoChangeValue::undo(void)
{
    // Restore the old value
    target->setVar(pos,val);
    if(val.first < -1)
	engine->getTermTable()->getVariable(val.first)->addReference(this);
    // Variables have a reverse reference mechanism to speed up
    // the substitution process. If the term to be substituted was
    // a variable, on undo we add the reference back.
};

void UndoChangeValue::print(ostream * os) const
{
    target->vcprint(os,0);
    *os << " at pos [" << pos << "] put value: ";
    engine->getTermTable()->print(val,os);
};

void UndoChangeValue::toxml(XmlWriter * writer) const{
    writer->startTag("changeValue")
	->addAttrib("pos",pos);
    if(time== -1 || time >= ATEND)
	writer->addAttrib("at","end");
    else
	writer->addAttrib("at",time);

    ToXMLKey w(writer, engine);

    writer->startTag("from");
    w(val);
    writer->endTag();

    writer->startTag("to");
    w(new_val);
    writer->endTag();

    target->vctoxml(writer);
    writer->endTag();
};


