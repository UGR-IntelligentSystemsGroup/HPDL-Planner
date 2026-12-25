#ifndef TERM_HH
#define TERM_HH

#include "core/common/constants.hh"
#include <string>
#include "core/common/type.hh"
#include <assert.h>
#include <sstream>
#include "output/xmlwriter.hh"

using namespace std;

class Unifier;

/**
 * This abstract class implements the basic functionality of the elements
 * of term type. Constants and Variables.
 */
class Term : public virtual SessionObject
{
    public:

	/**
	  @brief Term constructor
	  */
	Term(Engine * e, int id) : SessionObject(e) {this->id=id;};

	Term(Engine * e, int id, const vctype * v) : SessionObject(e), types(*v) {this->id=id;};

	Term(Engine * e = 0) : SessionObject(e) {id=-1;};

	Term(Engine * e, const Term * other) : SessionObject(e), types(other->types) {this->id=id;};

	virtual ~Term(void) {};

	/**
	 * @brief Checks whether the term is a variable
	 */
	virtual bool isVariable(void) const {return false;};

	/**
	 * @brief Checks whether the term is a constant
	 */
	virtual bool isConstant(void) const {return false;};

	/**
	  @brief Creates a duplicate of the term
	  */
	virtual Term * clone(void) const=0;

	/**
	  @brief Specifies a type compatible with the term
	  */
	inline void addType(Type * t) {assert(t != 0); types.push_back(t);};

	/**
	 * Performs the union of the term's types with those of the vector passed as argument.
	 * @param vt The vector of types to add.
	 * @see addTypes2
	 */
	inline void addTypes(const vector<Type *> * vt) {types.insert(types.end(),vt->begin(),vt->end());};

	/**
	 * Performs the union of the term's types with those of the vector passed as argument.
	 * The method checks that when adding the new types no duplicates are generated.
	 * @param vt The vector of types to add.
	 * @see addTypes
	 */
	inline void addTypes2(vector<Type *> * vt)
	{
	    vector<Type *>::iterator i, e = vt->end();
	    for(i=vt->begin();i!=e;i++)
	    {
		if(!hasType(*i))
		    types.push_back(*i);
	    }
	};

	/**
	 * Performs the specialization of the term's types.
	 * The types contained in the vt structure must be subtypes of the
	 * current type of the term.
	 * @param vt The vector of types to which we want to specialize.
	 * @see addTypes
	 * @return It will return true on success.
	 */
	bool specializeTypes(vector<Type *> * vt)
	{
	    if(types.empty()){
		addTypes(vt);
		return true;
	    }

	    vector<Type *> aux;
	    vector<Type *>::iterator i, e = vt->end(),j, k = types.end();
	    for(i=vt->begin();i!=e;i++)
		for(j=types.begin();j!=k;j++)
		    if((*i)->isSubTypeOf(*j)){
			aux.push_back(*i);
			break;
		    }

	    if(aux.empty())
		return false;
	    else {
		types.clear();
		addTypes(&aux);
	    }
	    return true;
	};

	/**
	 * Performs the specialization of the term's types.
	 * The type t must be a subtype of one of the current types of the term.
	 * @param t The type to which we want to specialize.
	 * @see addTypes
	 * @return It will return true on success.
	 */
	bool specializeTypes(Type * t)
	{
	    if(types.empty()){
		addType(t);
		return true;
	    }

	    vector<Type *>::iterator j, k = types.end();
	    for(j=types.begin();j!=k;j++)
		if(t->isSubTypeOf(*j)){
		    types.clear();
		    addType(t);
		    return true;
		}

	    return false;
	};

	/**
	  @brief Returns the first type of the term.
	  @return the first type or getEndType() if the term is of type object.
	  */
	inline typecit getBeginType(void) const {return types.begin();};

	/**
	  @brief Returns an iterator one past the last element.
	  */
	inline typecit getEndType(void) const {return types.end();};

	/**
	  @brief Returns the type pointed to by the iterator.
	  */
	inline const Type * getType(typecit i) const {return (*i);};

	inline vctype * getTypes(void) {return &types;};

	/**
	  @brief Something is of type object if it has no associated types.
	  */
	inline bool isObjectType(void) const {return types.empty();};

	/**
	  @brief Returns true if the term is of the given type, false otherwise
	  */
	virtual bool isType(const Type *t) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->isSubTypeOf(t)) return true; return false;};

	virtual bool hasType(const Type *t) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->equal(t)) return true; return false;};

	virtual bool hasTypeId(int id) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->getId()== id) return true; return false;};

	/**
	  @brief Removes the types associated with the term
	  */
	inline void clearTypes(void) {types.clear();};

	virtual const char * getName(void) const = 0;

	virtual void setName(const char * n) = 0;

	inline int getId(void) const {return id;};

	inline void setId(int i) {id = i;};

	virtual void print(ostream * out, int indent=0) const = 0;

	virtual const char * toString(void) const {static string s; ostringstream os; print(&os,0); s = os.str(); return s.c_str();};

	/**
	 * Returns in an xml document the description of the task.
	 * @param os The stream to write to.
	 **/
	virtual void toxml(ostream * os) const{
	    XmlWriter * writer = new XmlWriter(os);
	    toxml(writer);
	    writer->flush();
	    delete writer;
	};

	/**
	 * Returns in an xml document the description of the task.
	 * @param writer The object to write to.
	 **/
	virtual void toxml(XmlWriter * writer) const = 0;

    protected:
	vctype types;
	int id;
};

struct PrintTerm
{
    PrintTerm(ostream * os) {this->os=os;};

    void operator()(const Term * t) const
    {
	t->print(os);
    };

    ostream * os;
};


#endif
