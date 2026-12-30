#include "core/htn/taskheader.hh"
#include <sstream>
#include "core/domain/domain.hh"
#include "core/htn/primitivetask.hh"

TaskHeader::TaskHeader(Engine * e, int id, int mid)
    : SessionObject(e), Task(e, id,mid)
{
};

TaskHeader::TaskHeader(Engine * e, int id, int mid, const KeyList * v)
    : SessionObject(e), Task(e, id,mid,v)
{
};

TaskHeader::TaskHeader(Engine * e, const TaskHeader * t)
    : SessionObject(e), Task(e, t->id,t->getMetaId(),t->getParameters())
{
};

Expression *TaskHeader::clone(void) const
{
 return new TaskHeader(engine, this);
};

bool TaskHeader::isInlineTask() const
{
    if (!engine || !engine->getDomain())
        return false;
    Domain * d = engine->getDomain();
    TaskTableRange r = d->getTaskRange(id);
    for (tasktablecit i = r.first; i != r.second; ++i) {
        const PrimitiveTask * pt = dynamic_cast<const PrimitiveTask *>((*i).second);
        if (pt && pt->isInline())
            return true;
    }
    return false;
}

void TaskHeader::print(ostream * os,int indent) const
{
	string s(indent,' ');

	if (isInlineTask()) {
		// an empty method network is filled with the inline filler action
		// (`noop-empty` in the HDDL frontend): write it as the HPDL frontend
		// writes an empty `:inline` task, so the tree does not show an action
		// that is not in the plan
		*os << s << "(:inline ())" << endl;
		return;
	}

	*os << s << "(" << getName();
	for_each(parameters.begin(),parameters.end(), PrintKey(os, engine));
	* os << ")" << endl;
};

void TaskHeader::toxml(XmlWriter * writer, bool complete) const{
    writer->startTag("task")
	->addAttrib("name",getName())
	->startTag("parameters");
    for_each(parameters.begin(),parameters.end(), ToXMLKey(writer, engine));
    writer->endTag()
	->endTag();
};

pkey TaskHeader::getTermId(const char * name) const
{
    keylistcit i = searchTermName(name);
    if(i != parameters.end())
        return (*i);
    else
        return make_pair(-1,-1);
};

bool TaskHeader::hasTerm(int id) const
{
    return searchTermId(id) != parameters.end();
};

void TaskHeader::renameVars(Unifier * u, VUndo * undo)
{
    varRenaming(u,undo);
}

