#include "core/lang/literal.hh"
#include "core/lang/goals/goal.hh"
#include <sstream>
#include "core/planner/state.hh"
#include "core/common/constants.hh"
#include "core/domain/domain.hh"
#include "input/papi.hh"
#include "core/domain/problem.hh"
#include "core/lang/effects/literaleffect.hh"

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

