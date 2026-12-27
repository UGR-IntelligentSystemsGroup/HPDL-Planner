#ifndef UNDOCLINKS
#define UNDOCLINKS

#include "core/common/constants.hh"
#include "core/undo/undoElement.hh"

class Task;

using namespace std;

/**
 * Class to undo the changes on the causal structure after a
 * backtracking.
 */
class UndoCLinks: public UndoElement
{
    public:
	explicit UndoCLinks(Engine * e = 0) : SessionObject(e), UndoElement(e) {};
	virtual void print(ostream * os) const ;
	virtual void undo(void);

	virtual bool isUndoCLinks(void) const {return true;};
	virtual ~UndoCLinks(void) {};

	// key of the task to remove
	const Task * key;

	virtual UndoElement * clone(void) const {
	    UndoCLinks * ul = new UndoCLinks(engine);
	    ul->key = key;
	    return ul;
	};

	virtual void toxml(XmlWriter * writer) const;
};

#endif
