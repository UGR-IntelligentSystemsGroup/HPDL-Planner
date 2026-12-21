#include "hpdl/lang/literal.hh"
#include "hpdl/lang/goals/goal.hh"
#include <sstream>
#include "hpdl/planner/state.hh"
#include "hpdl/common/constants.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/lang/effects/literaleffect.hh"

Literal::Literal(Engine * e, int id, int mid)
    : SessionObject(e), Header(e, id,mid)
{
    producer = 0;
}

Literal::Literal(Engine * e, int id, int mid, const KeyList * param)
    : SessionObject(e), Header(e, id,mid,param)
{
    producer = 0;
}

Literal::Literal(Engine * e, const Literal * other) 
    : SessionObject(e), Header(e, other)
{
    producer = other->producer;
};

void Literal::printL(ostream * os, int indent) const
{
	string s(indent,' ');
	*os << s;
	if (producer)
	    *os << "[" << producer->getName() << "] ";

	headerPrint(os);
}

void Literal::toxmlL(XmlWriter * writer) const
{
    writer->startTag("predicate")
	->addAttrib("name",getName());

    for_each(parameters.begin(),parameters.end(),ToXMLKey(writer, engine));
    writer->endTag();
};

pkey Literal::getTermIdL(const char * name) const
{
    keylistcit i = searchTermName(name);
    if(i != parameters.end())
        return (*i);
    else
        return make_pair(-1,-1);
}

bool Literal::hasTermL(int id) const
{
    return searchTermId(id) != parameters.end();
}

void Literal::renameVarsL(Unifier * u, VUndo * undo)
{
    varRenaming(u,undo);
}

