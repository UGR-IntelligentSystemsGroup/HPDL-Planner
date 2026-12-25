#ifndef TEXTTAG_HH
#define TEXTTAG_HH   

#include "core/common/constants.hh"
#include "core/common/tag.hh" 
#include "core/common/parameterContainer.hh"

class Engine;

using namespace std;

/** 
 * function to process the metatags of interpreted text.
 * @param input The string to process.
 * @param pc The object that contains a list of named parameters that we can
 * replace in the given string.
 **/
string processTextTag(Engine * engine, const string & input, const ParameterContainer * pc);

/**
 * This class implements a meta-property that contains a text string.
 **/
class TextTag : public Tag{
    public:
	/**
	 * Constructor.
	 * @param n the name that the meta-property will have.
	 **/
	TextTag(const char * n);

	inline void setValue(const char * s) {value =s;};

	inline const char * getValue(void) const {return value.c_str();};

    protected:
	/// The content of the meta-property
	string value;
};
#endif /* METATEXT_HH */
