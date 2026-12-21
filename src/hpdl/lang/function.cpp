#include "hpdl/lang/function.hh"

Function::Function(Engine * e, int id, int mid, bool p, double val) 
    : SessionObject(e), LiteralEffect(e, id,mid), value(-1,val) 
{
};

Function::Function(Engine * e, int id, int mid, bool p, double val, const KeyList * parameters) 
    : SessionObject(e), LiteralEffect(e, id,mid,parameters,p), value(-1,val) 
{
};

Function::Function(Engine * e, const Function *c) 
    : SessionObject(e), LiteralEffect(e, c) 
{
    value = c->getValue();
};

Literal * Function::cloneL(void) const{
    return new Function(engine, this);
};

void Function::printL(ostream * os, int indent) const 
{
    string s(indent,' '); 
    *os << s << "(= ";
    headerPrint(os);
    *os << s;
    engine->getTermTable()->print(value,os);
    *os << ")";
};

void Function::toxml(XmlWriter * writer) const {
    writer->startTag("function")
	->addAttrib("name",getName())
	->startTag("value");

    ToXMLKey s(writer, engine);
    s(value);
    writer->endTag();
    for_each(parameters.begin(),parameters.end(),s);
    writer->endTag();
};

