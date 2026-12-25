#ifndef XMLWRITER_HH
#define XMLWRITER_HH

#include "core/common/constants.hh"
#include <iostream>
#include <stack>
#include <string>
#include <sstream>

using namespace std;

/**
 * This class tries to ease the work of writing information in XML format.
 * It properly escapes special characters and performs the opening and closing
 * of tags.
 */
class XmlWriter{
    public:
	/**
	 * The constructor.
	 * @param os The stream where the xml will be written. It must not be closed while
	 * XmlWriter has not been released.
	 **/
	XmlWriter(ostream * os);

	/**
	 * The class destructor.
	 **/
	~XmlWriter(void);

	/**
	 * Opens an element.
	 * @param el the name of the element.
	 **/
	XmlWriter * startTag(const char * name);

	/**
	 * Closes the last open element. 
	 **/
	XmlWriter * endTag();

	/**
	 * Closes all the tags opened so far.
	 **/
	void flush();

	/**
	 * Adds an attribute to the currently open tag.
	 * @param name The name.
	 * @param value the content.
	 **/
	XmlWriter * addAttrib(const char * name, const char * value);

	/**
	 * Adds an attribute to the currently open tag.
	 * @param name The name.
	 * @param value the content.
	 **/
	XmlWriter * addAttrib(const char * name, int value);

	/**
	 * Adds an attribute to the currently open tag.
	 * @param name The name.
	 * @param value the content.
	 **/
	XmlWriter * addAttrib(const char * name, double value);

	/**
	 * Adds an attribute to the currently open tag.
	 * @param name The name.
	 * @param value the content.
	 **/
	XmlWriter * addAttrib(const char * name, const string & value);

	/**
	 * Adds "character data" content to an open tag.
	 * @param value the content.
	 **/
	XmlWriter * addCharacter(const char * value);

	/**
	 * Adds "character data" content to an open tag.
	 * @param value the content.
	 **/
	XmlWriter * addCharacter(const string & value);

	/**
	 * Sets the number of spaces to leave each time a
	 * new tag is opened.
	 * @param n the number of spaces to leave.
	 **/
	inline void setDefaultIndent(int n) {indent = n;};

    protected:
	/** The stream where we will write the information */
	ostream * flow;
	/** The stack of open tags */
	stack<string> stk;
	/** The attribute list of the current tag */
	ostringstream * attribs;
	/** The character data of the current tag */
	ostringstream * text;
	/** Default number of indentations */
	int indent;
	/** Flag marking whether a tag is open */
	bool open;

	/**
	 * This function escapes the reserved characters in
	 * xml
	 * @param flow the stream to write to.
	 * @param content the content to escape and write to the stream.
	 **/
	void escapeXml(ostream * flow, const char * content);
};

#endif /* XMLWRITER_HH */
