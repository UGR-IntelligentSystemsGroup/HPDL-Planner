#ifndef CONSTANTSYMBOL_H
#define CONSTANTSYMBOL_H
#include "core/common/constants.hh"
#include "core/common/term.hh"
#include <string>
#include <iostream>

using namespace std;

class ConstantSymbol: public Term
{
    public:
        ConstantSymbol(Engine * e, const char * n, int id) : SessionObject(e), Term(e, id), name(n) {lineNumber=0; fileId=-1;};

        ConstantSymbol(Engine * e, const char * n, int id, const vctype * v) : SessionObject(e), Term(e, id, v), name(n) {lineNumber=0; fileId=-1;};

	ConstantSymbol(Engine * e, const ConstantSymbol * other) : SessionObject(e), Term(e, other), name(other->getName()) {lineNumber=other->lineNumber; fileId=other->fileId;};

        ConstantSymbol(Engine * e, const char * n) : SessionObject(e), Term(e, -1), name(n) {lineNumber=0; fileId=-1;};

	ConstantSymbol(Engine * e = 0) : SessionObject(e), Term(e) {lineNumber=0; fileId=-1; name = "";};

        virtual Term * clone(void) const;

        virtual bool isConstant(void) const {return true;};

        /**
          @brief Prints a description of the content of the constant.
          @param ostream Output stream to write to. cout by default.
         */
        virtual void print(ostream * os, int indent = 0) const;

        virtual void toxml(XmlWriter * writer) const;

	inline int getLineNumber(void) const {return lineNumber;};

	inline void setLineNumber(int i) {lineNumber = i;};

	inline int getFileId(void) const {return fileId;};

	inline void setFileId(int i) {fileId = i;};

	inline const char * getName(void) const {return name.c_str();};

	inline void setName(const char * n) {name = n;};

    protected:
	int lineNumber;
	int fileId;
	string name;
};

/**
 * Checks whether a constant symbol encodes a tp
 * @param p the key of the symbol.
 * @return true in that case
 */
bool isTimePoint(Engine * engine, const pkey & p);

/**
 * Returns the identifier of a time point, given
 * a pkey.
 * @param p the key of the symbol.
 * @return the id if the transformation is correct, -1 otherwise
 */
int extractTimePoint(Engine * engine, const pkey & p);

#endif
