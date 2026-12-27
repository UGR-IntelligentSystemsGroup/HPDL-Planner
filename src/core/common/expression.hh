#ifndef EXPRESSION_HH
#define EXPRESSION_HH
using namespace std;

#include "core/unify/unifier.hh"
#include "core/common/termTable.hh"
#include "core/common/unifiable.hh"
#include "output/xmlwriter.hh"

class Expression : public Unifiable
{
    public:
	explicit Expression(Engine * e = 0) : SessionObject(e), Unifiable(e) {};
	virtual ~Expression(void) {};

        virtual bool isGoal(void) const {return false;};
        virtual bool isAndGoal(void) const {return false;};
        virtual bool isEffect(void) const {return false;};
        virtual bool isAndEffect(void) const {return false;};
        virtual bool isLiteral(void) const {return false;};
        virtual bool isLiteralEffect(void) const {return false;};
        virtual bool isForallGoal(void) const {return false;};
        virtual bool isForallEffect(void) const {return false;};
        virtual bool isFluent(void) const {return false;};

	/**
	 * Returns a textual description of the object.
	 * @param out The stream to write to.
	 * @param indent, the number of spaces to leave as indentation before printing.
	 **/
	virtual void print(ostream * out, int indent=0) const {};

	/**
	 * Returns a string description of the object.
	 **/
        virtual const char * toString(void) const {
	    static string s; ostringstream os;
	    print(&os,0); s = os.str();
	    return s.c_str();
	};

	/**
	 * Makes an exact copy of the object.
	 **/
	virtual Expression * clone(void) const { return NULL; };

	/**
	 * Returns the task description in an xml document.
	 * @param os The stream to write to.
	 **/
	virtual void toxml(ostream * os) const{
	    XmlWriter * writer = new XmlWriter(os);
	    toxml(writer);
	    writer->flush();
	    delete writer;
	};

	/**
	 * Returns the task description in an xml document.
	 * @param writer The object to write into.
	 **/
	virtual void toxml(XmlWriter * writer) const {};
};

#endif
