#include "core/common/type.hh"
#include <assert.h>
#include "core/common/constantsymbol.hh"
#include "core/common/constants.hh"

void Type::addSuperType(Type * t){
    assert(t!=0);
    vector<Type *>::iterator i,e;

    e = parents.end();
    for(i=parents.begin(); i != e; i++) {
	if((*i)==t)
	    return;
	if((*i)->getId()==t->getId())
	    return;
    }
    parents.push_back(t);
    t->addSubType(this);
}

void Type::addSuperTypes(const vector<Type *> * v) 
{
    vector<Type *>::const_iterator i,e = v->end();
    for(i=v->begin();i!=e;i++)
	addSuperType((*i));
    //for_each(v->begin(),v->end(),AddV<Type>(&parents));
};

void Type::addSubType(Type * t){
    children.push_back(t);
}

bool Type::isSubTypeOf(const Type * type) const
{
    assert(type != NULL);
    int tid = type->getId();
    vector<Type *>::const_iterator i,e;
    e = parents.end();

    // reflexive relation
    if(tid == getId())
	return true;

    // transitive relation
    for(i=parents.begin();i!=e;i++)
    {
	if((*i)->getId() == getId())
	    return true;

	if((*i)->isSubTypeOf(type))
	    return true;
    }

    return false;
}

bool Type::equal(const Type * t) const
{
    if(!t)
	return false;
    //cerr << "Comparando... " <<  this->getId() << " " << t->getId() << " " << (this->getId() == t->getId()) << endl;
    return (this->getId() == t->getId());
}

void Type::addReferencedBy(const ConstantSymbol * cs)
{
    vconstants::const_iterator i,e;
    e = referencedBy.end();
    for(i=referencedBy.begin();i!=e;i++)
	if((*i)->getId() == cs->getId())
	    return;

    referencedBy.push_back(cs);

    vector<Type *>::iterator j,k;
    k = parents.end();
    k=parents.end();
    for(j=parents.begin();j!=k;j++)
    {
	((*j))->addReferencedBy(cs);
    }
};

void Type::toxml(XmlWriter * writer, bool super,bool sub) const{ 
    writer->startTag("type")
	->addAttrib("name",name)
	->addAttrib("id",getId());

    if(super && !parents.empty()){
	writer->startTag("subtype_of");
	vector<Type *>::const_iterator i,e;
	e = parents.end();
	for(i=parents.begin();i!=e;i++)
	    (*i)->toxml(writer,super,sub);
	writer->endTag();
    }
    else if(!super && sub && !children.empty()){
	writer->startTag("supertype_of");
	vector<Type *>::const_iterator i,e;
	e = children.end();
	for(i=children.begin();i!=e;i++)
	    (*i)->toxml(writer,super,sub);
	writer->endTag();
    }

    writer->endTag();
};


