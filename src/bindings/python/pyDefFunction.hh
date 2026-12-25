#ifndef PY_DEF_FUNCTION_HH
#define PY_DEF_FUNCTION_HH

using namespace std;

#include "core/common/constants.hh"
#include <limits.h>
#include "core/lang/literal.hh"
#include "bindings/python/pythonWrapper.hh"

/**
 * This class stores the PDDL function definitions and at the same time 
 * the definitions of the python functions.
 * Both are equivalent, they can be used in the same places of the 
 * domain and problem description. 
 * They differ when evaluating them (calling python), or when looking up the
 * Function object stored in the state. 
 * @see Function
 */

class PyDefFunction: public Literal 
{
  public:
      /**
       * Class constructor.
       * @param id the identifier of the instance
       * @param mid the meta-identifier
       */
      PyDefFunction(Engine * e, int id, int mid);

      /**
       * Class constructor.
       * @param id the identifier of the instance
       * @param mid the meta-identifier
       * @param parameters A list of parameters 
       */
      PyDefFunction(Engine * e, int id, int mid, const KeyList * parameters);

      /**
       * Class destructor.
       */
      virtual ~PyDefFunction(void);

      /**
       * Always returns true.
       */
      virtual bool isFunction(void) const {return true;};

      /**
       * Distinguishes between normal definitions and
       * python function definitions.
       */
      inline bool isPython(void) const {return code != 0;};

      /**
       * Sets the code of a python function.
       */
      inline void setCode(PyObject * c) {code = c;};

      /**
       * Returns the code associated with the function.
       */
      inline PyObject * getCode(void) const {return code;};

      /**
       * Sets the python code without compiling it
       */
      virtual bool setCode(const char * c);

      /**
       * Returns a string description of the function
       * definition.
       * @return a string pointer with the description of the object.
       */
      virtual const char * toString(void) const {static string s; ostringstream os; printL(&os,0); s = os.str(); return s.c_str();}; 

      /**
       * Prints a description of the object to an output stream.
       */
      virtual void printL(ostream * os, int indent=0) const;

      virtual void vcprint(ostream * os, int indent=0) const {printL(os,indent);};

      /**
       * Returns the description of the task in an xml document.
       * @param writer the object to write to.
       **/
      virtual void toxml(XmlWriter * writer) const;

      /**
       * Returns the description of the task in an xml document.
       * @param writer the object to write to.
       **/
      virtual void toxmlL(XmlWriter * writer) const {toxml(writer);};

      virtual void vctoxml(XmlWriter * w) const {toxml(w);};

      /**
       * Adds a type to the list supported by the function
       */
      virtual void compAddType(Type * t) {assert(t != 0); types.push_back(t);};

      /**
       * Adds the list of types supported by the function.
       */
      virtual void addTypes(const vector<Type *> * vt) {types.insert(types.end(),vt->begin(),vt->end());};

      /**
	@brief Returns the first type of the term. 
	@return the first type or getEndType() if the term is of type object.
	*/
      virtual typecit getBeginType(void) const {return types.begin();};

      /**
	@brief Returns an iterator one past the last element. 
	*/
      virtual typecit getEndType(void) const {return types.end();};

      /**
	@brief Returns the type pointed to by the iterator. 
	*/
      virtual const Type * getType(typecit i) const {return (*i);};

      virtual vctype * getTypes(void) {return &types;};

      /**
	@brief Something is of type object if it has no associated types.
	*/
      virtual bool isObjectType(void) const {return types.empty();};

      /**
	@brief Returns true if the term is of the given type, false otherwise
	*/
      virtual bool isType(const Type *t) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->isSubTypeOf(t)) return true; return false;};

      virtual bool hasType(const Type *t) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->equal(t)) return true; return false;};

      virtual bool hasTypeId(int id) const {for(typecit i=types.begin(); i!= types.end(); i++) if((*i)->getId()== id) return true; return false;};

      virtual void setPol(bool b) {};

      virtual bool getPol(void) const {return false;}

      virtual Literal * cloneL(void) const {return 0;};
	
  protected:

      virtual void clearTypes(void) {types.clear();};
      
      // python library object that holds the compiled code of the
      // function.
      PyObject * code;

      // the type of the element we are comparing
      // for now it has to be compatible with what is
      // defined in pddl
      vctype types;
};
#endif
