#ifndef METHOD_H
#define METHOD_H
#include "core/lang/literal.hh"
#include "core/lang/goals/goal.hh"
#include "core/htn/tasknetwork.hh"
#include "core/htn/compoundtask.hh"
#include "core/common/unifiable.hh"

class Method : public Unifiable, public ParameterContainer
{
    public:

	/**
	  @brief Constructor. Associates the method to the compound task t. The parameters of
	  task t are also assigned to the method, they are not cloned, they are the same ones.
	  @param t The compound task to which the method belongs.
	  @param tasknetwork (optional, null by default). The task network of the method. The
	  task network is passed by reference. This means that this object takes
	  charge of the pointer for all memory management purposes.
	  @see setTaskNetwork
	  */
	Method(Engine * e, int mid, const CompoundTask *t, TaskNetwork * tasknetwork=0);

	/**
	 * Copy constructor
	 */
	Method(Engine * e, const CompoundTask *t, const Method * other);

	/**
	  @brief Destructor
	  */
	virtual ~Method(void);

	/**
	  @brief Adds a new precondition to the method.
	  @description g It is added by reference to the object, this means that once
	  this object has been passed, the pointer should not be altered or freed.
	  @param g The precondition to add.
	  @author oscar
	  */
	inline void setPrecondition(Goal * g) {precondition = g;};

	inline Goal * getPrecondition(void) {return precondition;};

	/**
	  @brief Returns a pointer to the task network of the method
	  */
	inline TaskNetwork * getTaskNetwork(void) const {return tasknetwork;};

	/**
	  @brief Edits the task network of the method
	  @param tn: The new task network of the method
	  Precondition: The method cannot have any task network previously assigned.
	  @author oscar
	*/
	inline void setTaskNetwork(TaskNetwork *tn) {tasknetwork = tn;};

	/**
	  @brief Prints to the stream a descriptive string with the content of the method.
	  If the stream is null (by default) it is printed to standard output
	  */
	void print(ostream * os, int indent=0) const;

	virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

	void toxml(ostream * os) const;

	void toxml(XmlWriter * writer) const;

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

	/**
	  @brief Performs the cloning of a method.
	  It is odd to call this method. The clone of the compound task class
	  should be called.
	  */
	Method * clone(const CompoundTask * ct) const;

	virtual pkey getTermId(const char * name) const;

	virtual bool hasTerm(int id) const;

	virtual void renameVars(Unifier * u, VUndo * undo);

	virtual const char * getName(void) const;

	virtual void setName(const char * n);

	inline int getMetaId(void) const {return metaid;};

	inline void setMetaId(int i) {metaid = i;};

	virtual bool isReachable(ostream * err) const;

	virtual bool provides(const Literal * l) const;

    protected:
	const CompoundTask *compoundtask;
	Goal * precondition;
	TaskNetwork *tasknetwork;
	int metaid;
	/** This performs a mapping between the variables of the method
	 * and the variables used as parameters in the compound task
	 * containing it. The method and the containing compound task
	 * have different contexts
	 */
	vector<pair<int,int> > mapping;
};

#endif
