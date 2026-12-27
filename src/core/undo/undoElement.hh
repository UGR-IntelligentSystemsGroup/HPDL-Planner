#ifndef UNDOELEMENT
#define UNDOELEMENT

#include "core/common/constants.hh"
#include <iostream>
#include <vector>
#include "output/xmlwriter.hh"
using namespace std;

/**
 * This class tries to serve as a base for all those data structures
 * that keep information during the backtracking process to
 * undo the changes that were made on the data structures while going forward.
 * The information that has to be kept is too varied for this
 * base class to implement much functionality; what we try is
 * to have a root class to try to unify all the information.
 */

class UndoElement : public virtual SessionObject
{
    public:
	explicit UndoElement(Engine * e = 0) : SessionObject(e) {};
	// It is interesting to be able to show on screen the content of the
	// undo data structures. This makes debugging easier
	virtual void print(ostream * os) const = 0;
	// It is assumed that each element stores enough information to
	// be able to undo by itself without needing more parameters.
	virtual void undo(void) = 0;

	virtual bool isUndoChangeValue(void) const {return false;};
	virtual bool isUndoTypeValue(void) const {return false;};
	virtual bool isUndoARLiteralState(void) const {return false;};
	virtual bool isUndoChangeProducer(void) const {return false;};
	virtual bool isUndoCLinks(void) const {return false;};
	virtual bool isUndoChangeTime(void) const {return false;};
	virtual ~UndoElement(void) {};
	virtual UndoElement * clone(void) const = 0;

	/**
	 * Returns a description of the change made as an xml document.
	 **/
	virtual void toxml(ostream * os) const{
	    XmlWriter w(os);
	    toxml(&w);
	    w.flush();
	};

	virtual void toxml(XmlWriter * writer) const = 0;
};

typedef vector<UndoElement *> VUndo;
typedef VUndo::iterator undoit;
typedef VUndo::const_iterator undocit;

#endif
