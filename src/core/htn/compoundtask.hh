#ifndef COMPOUNDTASK_H
#define COMPOUNDTASK_H

#include "core/common/constants.hh"
#include "core/htn/task.hh"
#include "core/common/variablesymbol.hh"
#include "core/common/constants.hh"
#include "core/lang/goals/goal.hh"

class Method;
typedef vector<Method *>::const_iterator methodcit;
typedef vector<Method *>::const_iterator methodit;
typedef vector<Method *>::const_reverse_iterator methodcrit;

class CompoundTask: public Task
{
    public: 

	CompoundTask(Engine * e, int id, int mid);

	CompoundTask(Engine * e, int id, int mid, const KeyList * v);

	/**
	 * The copy constructor. Creates an exact copy of the compound task
	 * passed as argument.
	 * /param t the task to copy.
	 */
	CompoundTask(Engine * e, const CompoundTask * t);

	virtual ~CompoundTask(void);

	/**
	  @brief Adds a new method to the task.
	  @description Adds to the task the method pointed to by pointer m
	  @param m Pointer to the method to add.
	  */
	void addMethod(Method * m);

	/**
	 * @brief Returns an iterator pointing to the first method of the task.
	 */
	methodcit getBeginMethod(void) const {return methods.begin();}

	/**
	 * @brief Returns an iterator pointing to the element after the last method
	 */
	methodcit getEndMethod(void) const {return methods.end();};

	/**
	 * @brief Returns an iterator pointing to the first method of the task.
	 */
	methodit beginMethod(void) {return methods.begin();}

	/**
	 * @brief Returns an iterator pointing to the element after the last method
	 */
	methodit endMethod(void) {return methods.end();};

	/**
	 * @brief Returns an iterator pointing to the first method of the task.
	 */
	methodcrit getBeginRMethod(void) const {return methods.rbegin();}

	/**
	 * @brief Returns an iterator pointing to the element after the last method
	 */
	methodcrit getEndRMethod(void) const {return methods.rend();};

	/**
	  @brief Returns the number of methods of the task.
	  */
	int getNumOfMethods(void) const {return methods.size();}

	/**
	 * @brief Makes an exact copy of this object.
	 * @description The memory must be freed by the calling function with delete.
	 */
	virtual Expression * clone(void) const;

	/**
	  @brief Prints the content of the object to standard output.
	  @param os an output stream, standard output by default.
	  */
	virtual void print(ostream * os, int indent=0) const;

	virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

	/**
	 * This function writes the information about the compound task
	 * as an xml document.
	 * @param writer The object where we will dump the xml.
	 **/
	virtual void toxml(XmlWriter * writer) const {toxml(writer,true);};

	virtual void toxml(XmlWriter * writer, bool complete) const;

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

	virtual void printHead(ostream * os) const;

	void prettyPrint(ostream * os) const;

	virtual bool isCompoundTask(void) const {return true;};

	virtual pkey getTermId(const char * name) const;

	virtual bool hasTerm(int id) const;

	virtual void renameVars(Unifier * u, VUndo * undo);

	virtual bool isReachable(ostream * err) const;

	virtual bool provides(const Literal * l) const;

	/**
	 * Sets the pruning flag for the methods.
	 * Ver first.
	 * /param v the new value.
	 */
	inline void setFirst(bool v = true) {first = v;};

        /**
         * Selects the methods to expand randomly in 
         * instead of by order
         **/
	inline void setRandom(bool v = true) {random = v;};

	/**
	 * Checks the pruning flag
	 */
	inline bool isFirst(void) const {return first;};

	/**
	 * Checks the random flag in the method selection 
	 */
	inline bool isRandom(void) const {return random;};


	inline void setTPoints(unsigned int first, unsigned int second) {tpoints.first = first; tpoints.second = second;};

	inline TPoints getTPoints(void) const {return tpoints;};


    protected:
	/** The methods contained in the compound task */
	vector<Method *> methods;
	/** This flag is used to prune the rest of the methods when the
	 * preconditions of a method have been satisfied successfully. */
	bool first;
        /**
         * Random mode in the method selection
         **/
        bool random;

	TPoints tpoints;
};

#endif
