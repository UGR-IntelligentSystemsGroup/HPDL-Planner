#ifndef DOMAIN_H
#define DOMAIN_H
#include "core/htn/method.hh"
#include <vector>
#include <unordered_map>
#include <assert.h>
#include "core/common/type.hh"
#include "core/lang/literal.hh"
#include "core/lang/axiom.hh"
#include "output/xmlwriter.hh"
#include "core/common/meta.hh"

typedef std::unordered_multimap<int, Task *> TaskTable;
typedef std::unordered_multimap<int, Literal *> LiteralTable;
typedef std::unordered_multimap<int, Axiom *> AxiomTable;
typedef std::pair<TaskTable::const_iterator, TaskTable::const_iterator> TaskTableRange ;
typedef std::pair<LiteralTable::const_iterator, LiteralTable::const_iterator> LiteralTableRange ;
typedef std::pair<AxiomTable::const_iterator, AxiomTable::const_iterator> AxiomTableRange ;
typedef std::vector<Type *> TypeTable;

typedef TypeTable::const_iterator typetablecit;
typedef TypeTable::iterator typetableit;
typedef TaskTable::const_iterator tasktablecit;
typedef TaskTable::iterator tasktableit;
typedef LiteralTable::const_iterator literaltablecit;
typedef LiteralTable::iterator literaltableit;
typedef AxiomTable::const_iterator axiomtablecit;
typedef AxiomTable::iterator axiomtableit;
typedef constantTable::const_iterator constablecit;

typedef std::unordered_map<std::string, int , icaseDJBHash, ieqstr> LDictionary;
typedef LDictionary::const_iterator ldictionarycit;
typedef LDictionary::iterator ldictionaryit;

ldictionaryit SearchDictionary(LDictionary * dict, const char * key);

typedef std::vector<int> TypeRelations;

using namespace std;

class Domain : public SessionObject
{
    public:

	Domain(Engine * e = 0);

	/**
	  @brief Constructor
	  @param name the name of the domain
	  */
	Domain(Engine * e, const char * n);

	virtual void print(ostream * out, int nindent=0) const;

	virtual void toxml(ostream * out) const;

	virtual void toxml(XmlWriter * writer) const;

	/**
	 * Writes the type hierarchy in xml format.
	 **/
	virtual void typeHierarchyToxml(XmlWriter * writer) const;

	/**
	  @brief Destructor
	  */
	virtual ~Domain(void);

	/**
	 * @brief Adds a task to the task table.
	 * @param task the task to add, careful! a copy of the pointer is made,
	 * the destructor of this class is in charge of freeing the memory.
	 * @author oscar
	 */
	void addTask(Task * task);
	/**
	 * @brief Counts the number of tasks with the given name.
	 * @param name, the identifier of the tasks to count.
	 * @author oscar
	 */
	int countTaskElements(int id) const;
	/**
	 * @brief Returns the iterators needed to traverse the tasks with
	 * a given name (key).
	 * @description There may be several tasks with the same name but with a different
	 * number of arguments. This function is used to traverse them.
	 * Example: TaskTableRange r = getTaskRange("pepito");
	 * for(taskHash::const_iterator it = r.first; it != r.second; ++i) {const Task * t = (*it).second;}
	 * @return the range.
	 * @author oscar
	 */
	TaskTableRange getTaskRange(int id) const {return tasktable.equal_range(id);};
	/**
	 * @brief Returns an iterator with the content of the first task.
	 * @param range The range returned by the getTaskRange function
	 * @see getTask
	 * @see getTaskRange
	 * @return an iterator
	 * @author oscar
	 */
	inline tasktablecit getBeginRangeTask(TaskTableRange range) const {return range.first;};

	inline tasktablecit getEndRangeTask(TaskTableRange range) const {return range.second;};

	/**
	 * @brief Returns an iterator with the content of the i-th task.
	 * @param range The range returned by the getTaskRange function
	 * @param it, the iterator returned by a previous call to getFirstTask or
	 * a getNextElement
	 * @see getTask
	 * @see getFirstTask
	 * @see getTaskRange
	 * @return an iterator
	 * @author oscar
	 */
	tasktablecit getNextTask(TaskTableRange range,tasktablecit it) const;
	/**
	 * @brief Deletes the element pointed to by the iterator.
	 * @param it The iterator
	 * @author oscar
	 * @return true on failure, false otherwise
	 */
	bool deleteTask(tasktablecit it);

	/**
	  @brief Returns an iterator to the first element of the task table
	  */
	inline tasktablecit getBeginTask(void) const {return tasktable.begin();};

	/**
	  @brief Returns an iterator one past the last element of the
	  type table
	  */
	inline tasktablecit getEndTask(void) const {return tasktable.end();};

	/**
	  @brief Returns the type pointed to by the iterator
	  */
	inline const Task * getTask(tasktablecit i) const {return (*i).second;};

	/**
	  @brief Returns the task with the given metaId
	  */
	const Task * getTaskMetaID(int id, int MetaID) const;

	// Operations on the literal table.
	void addLiteral(Literal * l);

	int countLiteralElements(int id) const;

	LiteralTableRange getLiteralRange(int id) const {return literaltable.equal_range(id);};

	inline literaltablecit getBeginRangeLiteral(LiteralTableRange range) const {return range.first;};

	inline literaltablecit getEndRangeLiteral(LiteralTableRange range) const {return range.second;};

	literaltablecit getNextLiteral(LiteralTableRange range,literaltablecit it) const;

	bool deleteLiteral(literaltablecit it);

	inline literaltablecit getBeginLiteral(void) const {return literaltable.begin();};

	inline literaltablecit getEndLiteral(void) const {return literaltable.end();};

	inline const Literal * getLiteral(literaltablecit i) const {return (*i).second;};

	// Operations on the axiom table.
	void addAxiom(Axiom * a);

	int countAxiomElements(int id) const;

	AxiomTableRange getAxiomRange(int id) const {return axiomtable.equal_range(id);};

	inline axiomtablecit getBeginRangeAxiom(AxiomTableRange range) const {return range.first;};

	inline axiomtablecit getEndRangeAxiom(AxiomTableRange range) const {return range.second;};

	axiomtablecit getNextAxiom(AxiomTableRange range,axiomtablecit it) const;

	bool deleteAxiom(axiomtablecit it);

	inline axiomtablecit getBeginAxiom(void) const {return axiomtable.begin();};

	inline axiomtablecit getEndAxiom(void) const {return axiomtable.end();};

	inline const Axiom * getAxiom(axiomtablecit i) const {return (*i).second;};


	/**
	  @brief Adds a new type to the type tree. If it already exists it returns
	  a pointer to the existing type.
	  @param t the name of the type
	  @return the added or found type
	  */
	const Type * addType(const char * t);

	const Type * addType(Type * type);

	/**
	  @brief Looks for a type from its name.
	  @param t the name of the type
	  @return The type searched for. Null in case it is not found.
	  */
	const Type * getType(const char * name);

	/**
	  @brief Looks for a type from its name.
	  @param t the name of the type
	  @return The type searched for. Null in case it is not found.
	  */
	Type * getModificableType(const char * name);

	inline Type * getModificableType(int id) {return typetable[id];};

	/**
	  @brief Checks whether the type is defined
	  in the type table
	  @param t the name of the type
	  @return true if found, false otherwise
	  */
	bool isDefined(const char * t);

	/**
	  @brief supertype becomes the supertype of base
	  @param base the base type
	  @param supertype the supertype we want to assign
	  */
	void setSuperType(const Type * base, Type * supertype);

	/**
	  @brief Returns an iterator to the first element of the type table
	  */
	inline typetablecit getBeginType(void) const {return typetable.begin();};

	/**
	  @brief Returns an iterator one past the last element of the
	  type table
	  */
	inline typetablecit getEndType(void) const {return typetable.end();};

	/**
	  @brief Returns the type pointed to by the iterator
	  */
	inline const Type * getType(typetablecit i) {return (*i);};

	inline const Type * getType(int id) {return typetable[id];};

	/**
	  @brief Returns a list of tasks that unify with the TaskHeader passed as argument.
	  @description A Task whose header or purpose unifies with TaskHeader is searched for.
	  It is cloned and the arguments are instantiated. It is added to the returned list.
	  @param th The task header
	  @return a pointer to a vector of tasks that must be freed by the calling function.
	  (Both the vector and the pointers it contains).
	  The vector will be empty in case no task that unifies is found.
	  */
	vector<Task *> * getUnifyTask(TaskHeader * th, vector<VUndo *> * undo) const;

	/**
	  @brief Add a PDDL 2.2 requirement to the requires list.
	  @param requirement the requirement to add (i.e. "strips")
	  @return */
	void addRequirement(const char * requirement);

	/**
	  @brief Look for the requirements of the domain.
	  @param requirement the requirement to search.
	  @return true if this is a requirement on the current domain, false otherwise*/
	bool hasRequirement(const char * requirement);

	/** flag vars for avoid to show repeat error msg */
	bool errtyping;
	bool errfluents;
	bool errdisjunctive;
	bool errexistential;
	bool erruniversal;
	bool errnegative;
	bool errconditionals;
	bool errmetatags ;
	bool errhtn;
	bool errder;
	bool errdurative;

	// flag to avoid defining the domain twice
	bool loaded;

	// dictionaries to transform names
	// into identifiers
	/** Dictionary for the identifiers of the literals */
	LDictionary ldictionary;
	/** Dictionary for the task names */
	LDictionary tdictionary;
	/** Dictionary for the identifiers of the constants */
	LDictionary cdictionary;
	// metainformation of the elements (variables, actions, literals...
	// they can also appear in ldictionary).
	MetaInfo metainfo;

	inline const char * getMetaName(int mid) {assert(mid >= 0 && mid < (int) metainfo.size()); return metainfo[mid]->name.c_str();};

	inline void setMetaName(int mid, const char * n) {assert(mid >= 0 && mid < (int) metainfo.size()); assert(n); metainfo[mid]->name = n;};

	inline const char * getName(void) const {return name.c_str();};

	inline void setDomainName(const char * n) {name = n;};

	/**
	 * Builds the table of inheritance relations.
	 * To avoid continuously traversing the type tree during the type intersection
	 * in unifications, which can
	 * be expensive if the type tree is deep, or if a variable has multiple types
	 * we create the inheritance relations table typerelations.
	 */
	void buildTypeRelations(void);

	/**
	 * Returns true if the type of index i is a subtype of the type of index j.
	 * @param i the first type
	 * @param j the second type
	 * @return a boolean value
	 */
	inline bool isSubType(int i, int j) {return typerelations[i*ntypes+j];};

	/**
	 * Prints the relations table.
	 * May be useful for debugging.
	 * @param os stream to write to.
	 */
	void printTypeRelations(ostream * os) const;

	/**
	 * Returns true if the domain is timed
	 * false otherwise.
	 */
	inline bool isTimed(void) const {return istimed;};

	// Different configuration flags.

	/** Selected time unit */
	TimeUnit FLAG_TIME_UNIT;

	/** When the plan starts */
	time_t FLAG_TIME_START;

	/** What time format is used for printing */
	string TFORMAT;

	/** Control of the time-horizon */
	int MAX_THORIZON;
	int REL_THORIZON;

    protected:

	TaskTable tasktable; /**< Hash table to keep the definition of all the tasks
			       primitive or abstract */
	TypeTable typetable; /** Hash table to keep the type tree */

	/** This matrix stores the inheritance relations between two classes.
	 * If i and j are two type identifiers, i is a subtype of j if
	 * typerelations[i][j] is true
	 */
	TypeRelations typerelations;

	int ntypes;

	LiteralTable literaltable; /**< Hash table to keep the definition of all the
				     predicates used in the domain */
	AxiomTable axiomtable;

	string name;

	// the requirements on the planner imposed by the domain
	vector<string> requirements;

	/** Determines whether solving the problem will need the temporal data
	 * structures */
	bool istimed;

	/**
	 * Function to initialize the type structure
	 */
	void initTypes(void);
};


#endif
