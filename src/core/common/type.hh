#ifndef TYPE_H
#define TYPE_H
#include "core/common/constants.hh"
#include <string>
#include <vector>
#include <algorithm>
#include <iostream>
#include "output/xmlwriter.hh"

using namespace std;

class Type;
class ConstantSymbol;

typedef vector<Type *> vctype;
typedef vector<Type *>::iterator typeit;
typedef vector<Type *>::const_iterator typecit;
typedef vector<const ConstantSymbol *> vconstants;

/**
 * Class representing the user-defined types
 * in the domain.
 */
class Type {
    public:

    Type(const char * n, int i) :name(n) {id=i;lineNumber=0;fileId=-1;};

    Type(const char * n) :name(n) {id=-1;lineNumber=0;fileId=-1;};

    Type(void) {name="";id=-1;lineNumber=0;fileId=-1;};

    virtual ~Type(void) {};

    void addSuperType(Type * t);

    void addSuperTypes(const vector<Type *> * v);

    /**
      @brief returns true if this is a subtype of or equal to t
      */
    bool isSubTypeOf(const Type * t) const;

    /**
      @brief Checks whether two types are equal 
      */
    virtual bool equal(const Type * t) const;

    /**
      @brief Prints the content of the object to the standard output.
      @param indent the number of spaces to leave before the string.
      */
    virtual void print(ostream * os, int indent=0) const { string s(indent,' '); *os << s << name;};

    virtual void printSuperTypes(ostream * os) const;

    /**
     * Returns the task description in an xml document.
     * @param os The stream to write to.
     **/
    virtual void toxml(ostream * os, bool super = false, bool sub= false) const{
        XmlWriter * writer = new XmlWriter(os);
        toxml(writer,super,sub);
        writer->flush();
        delete writer;
    };

    /**
     * Returns the task description in an xml document.
     * @param writer The object to write to.
     **/
    virtual void toxml(XmlWriter * writer, bool super=false,bool sub = false) const;

    inline vector<Type *>::const_iterator getParentsBegin(void) const {return parents.begin();};

    inline vector<Type *>::const_iterator getParentsEnd(void) const {return parents.end();};

    inline const Type * getType(vector<Type *>::const_iterator i) const {return (*i);};

    inline bool isRoot(void) const {return parents.empty();};

    void addReferencedBy(const ConstantSymbol * cs);

    void addRefsBy(const vector<ConstantSymbol *> * cs) {for_each(cs->begin(),cs->end(),[this](const ConstantSymbol * c){addReferencedBy(c);});};

    inline vconstants::const_iterator getReferencedBegin(void) const  {return referencedBy.begin();};

    inline vconstants::const_iterator getReferencedEnd(void) const  {return referencedBy.end();};

    inline bool emptyReferencedBy(void) const {return referencedBy.empty();};

    inline int getNumberOfParents(void) const {return parents.size();};

    inline const char * getName(void) const {return name.c_str();};

    inline void setName(const char * n) {name = n;};

    inline int getId(void) const {return id;};

    inline void setId(int i) {id = i;};

    inline int getLineNumber(void) const {return lineNumber;};

    inline void setLineNumber(int i) {lineNumber = i;};

    inline int getFileId(void) const {return fileId;};

    inline void setFileId(int i) {fileId = i;};

    protected:
    vector<Type *> parents;
    vector<Type *> children;
    // this vector keeps inverse references of objects (constants) that
    // have this type associated. This way, if for example I have (forall (?x - type))
    // I can quickly find the constants that are of type "type"
    vconstants referencedBy;
    string name;
    int id;
    int lineNumber;
    int fileId;

    /**
     * Adds a subtype to a given type.
     */
    void addSubType(Type * t);
};

struct PrintTree
{
    PrintTree(ostream * os) {this->os = os; indent=0;};
    PrintTree(ostream * os, int nindent) {this->os = os; indent=nindent;};
    void operator()(const Type * t) const
    {
    if(strcmp("number", (char *) t->getName())!=0) {
        t->print(os,indent);
        t->printSuperTypes(os);
        *os << endl;
    }
    };

    ostream * os;
    int indent;
};


#endif
