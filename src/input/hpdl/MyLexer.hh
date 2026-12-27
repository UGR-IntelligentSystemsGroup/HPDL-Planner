#ifndef MyLexer_hh
#define MyLexer_hh

#include "core/common/constants.hh"
#include <string>
#include <iostream>
#include <unordered_map>
#include <ctype.h>
#ifdef yyFlexLexer
#undef yyFlexLexer
#endif
#include <FlexLexer.h>

typedef std::unordered_map<std::string, std::string , icaseDJBHash, ieqstr> str_hash;
typedef str_hash::const_iterator str_hashcite;
typedef str_hash::iterator str_hashite;

#define MAX_INCLUDE_DEPTH 10

typedef struct LexerContext{
    string fileName;
    ifstream * flow;
    struct yy_buffer_state * buffer;
    int line;
} LexerContext;

/*!
 * This class implements a lexical analyzer, using flex.
 */


class MyLexer: public yyFlexLexer
{
    public:
        /*! The line the analyzer is reading */
        int lineNum;

	inline int getLineNumber(void) const {return lineNum;};

	inline void setLineNumber(int ln) {lineNum = ln;};

        MyLexer(istream* arg_yyin=0, ostream* arg_yyout=0, Engine * e = 0);

        ~MyLexer();

        /**
          @brief Prints an error message.
          @param msg  The error message
          @return */
        void LexerError(const char* msg);

        void LexerWarning(const char* msg);

        /**
          @brief Sets the name of the file on which the parsing is being done.
          It is only necessary to generate the error messages.
          @param file  The file name.
          @return */
        inline void setFileName(const char * afile) {fileName = afile;};

        inline const char * getFileName(void) const {return fileName.c_str();};

	/**
	 * Switches to another stream, given as a file name
	 */
	void switchTo(string file);

	/**
	 * restores the previous state.
	 * @return false in case the stream stack is empty
	 */
	bool restore(void);

        /**
          @brief Get the number of errors during the parsing.
          @return */
        int getErrors(void) const {return n_errors;};

        int getWarnings(void) const {return n_warnings;};

        /** Count the number of errors during the parsing */
        int n_errors;
        int n_warnings;

        /** Session that owns the error stream. */
        Engine * engine;
        /** Error stream of the session (std::cerr if there is no session). */
        ostream * errStream(void) const { return (engine && engine->err()) ? engine->err() : &std::cerr; }

    private:
        /*! File name, to generate errors on screen */
        string fileName;
        /*! Holds a dictionary of words to substitute in the error messages */
        str_hash dictionary;

        /*! This function is called by the MyLexer constructor to build a
          hash container for the error symbols. Every time one of the
          keys is found in an error message it is substituted by its value. In that
          way we get more explanatory error messages.
         */
        void initErrorTable();

        /*! This function substitutes the words in a message by their synonyms in
            the dictionary.
            @return The message with the words changed. The returned string is
            static to the method so it does not have to be freed. Calling the method
            a second time alters the string returned the first time.
         */
        const char * replace(const char * msg);

	vector<LexerContext> stack;
};

extern MyLexer * lexer;

#endif
