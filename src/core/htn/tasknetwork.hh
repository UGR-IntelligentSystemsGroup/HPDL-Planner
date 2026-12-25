#ifndef TASKNETWORK_HH
#define TASKNETWORK_HH

#include "core/common/constants.hh"
#include "core/htn/task.hh"
#include "core/htn/taskheader.hh"
#include "core/htn/primitivetask.hh"
#include <assert.h>
#include <vector>
#include <sstream>
#include "core/unify/unifier.hh"
#include "output/xmlwriter.hh"

using namespace std;

typedef vector<Task *> TaskList;
typedef pair<string,int> str2intPair;
typedef vector<vector<int>*>::iterator intvvit;
typedef vector<vector<int>*>::const_iterator intvvcit;
typedef vector<int>::iterator intvit;
typedef vector<int>::reverse_iterator intvrit;
typedef vector<int>::const_reverse_iterator intvrcit;
typedef vector<int>::const_iterator intvcit;
typedef TaskList::const_iterator tasklistcit;
typedef TaskList::iterator tasklistit;

class TaskNetwork : public Unifiable {
public:

  /**
     @brief Destructor
  */
  virtual ~TaskNetwork(void);

  /*!
   * Default constructor.
   */
  explicit TaskNetwork(Engine * e = 0);

  /**
   * Builds a task network from a given vector
   * of tasks. It can build them sequentially
   * or in parallel.
   \param vt the vector of tasks
   \param parallel build them in parallel or not
   */
  TaskNetwork(Engine * e, vector<Task *> * vt, bool parallel);

  /*!
   Builds a task network with a single task,
   the one given as argument
   \param t the task
   */
  TaskNetwork(Engine * e, Task * t);

  /*!
   * Copy constructor.
   \param other task network to clone.
   */
  TaskNetwork(Engine * e, const TaskNetwork * other);

  /**
    @brief Adds a new task to the task network.
    @param t Pointer to the task
    \deprecated
   */
  int addTask(Task *t);

  /**
    @brief After building the task network with the addTask and link methods
    it is necessary to call this method so that it fixes the start
    and end points (fake nodes before the first tasks and after the
    last ones)
    \deprecated
  */
  void fixTaskNetwork(void);

  /*!
   * Joins the task network given as argument to this one, sequentially.
   * No cloning is performed, so care must be taken
   * when using the data structures of other, which
   * will be destroyed.
   * @param other the task network to join
   */
  void join(TaskNetwork * other);

  /*!
   * Joins the task network given as argument to this one, in parallel.
   * No cloning is performed, so care must be taken
   * when using the data structures of other, which
   * will be destroyed.
   \param other the task network to join
   */
  void merge(TaskNetwork * other);

  /**
    @brief Returns a task from its index.
    The index must not be out of range or the program will abort
  */
  inline const Task * getTask(int index) const {assert(index > -1 && index < (int) tasklist.size()); return tasklist[index];};

  inline Task * getModificableTask(int index)  {assert(index > -1 && index < (int) tasklist.size()); return tasklist[index];};

  /**
    @brief Returns an iterator to the first element of the tasklist table
  */
  inline tasklistcit getBeginTask(void) const {return tasklist.begin();};

  /**
    @brief Returns an iterator one past the last element of the
    tasklist table
  */
  inline tasklistcit getEndTask(void) const {return tasklist.end();};

  /**
    @brief Returns an iterator to the first element of the tasklist table
  */
  inline tasklistit getModificableBeginTask(void) {return tasklist.begin();};

  /**
    @brief Returns an iterator one past the last element of the
    tasklist table
  */
  inline tasklistit getModificableEndTask(void) {return tasklist.end();};

  /**
    @brief Returns the task pointed to by the iterator
  */
  inline const Task * getTask(tasklistcit i) const {return (*i);};

  /**
    @brief Returns the task pointed to by the iterator
  */
  inline const Task * getTask(tasklistit i) const {return (*i);};

  /**
    @brief Returns true if task A is performed immediately after task B
  */
  inline bool inmediatelyAfter(int taskA, int taskB) const {intvcit e = succ[taskB]->end(); for(intvcit i = succ[taskB]->begin();i != e; i++) if((*i) == taskA) return true; return false;};

  /**
    @brief Returns true if task A is performed immediately before task B
  */
  inline bool inmediatelyBefore(int taskA, int taskB) const {intvcit e = pred[taskB]->end(); for(intvcit i = pred[taskB]->begin();i != e; i++) if((*i) == taskA) return true; return false;};

  /**
    @brief Returns true if task A is performed immediately after task B, inline tasks are ignored
  */
  bool iAfter(int taskA, int taskB) const;

  /**
    @brief Returns true if task A is performed immediately before task B
  */
  bool iBefore(int taskA, int taskB) const;

  /**
    @brief Links tasks A and B (A before B)
  */
  inline void link(int taskA, int taskB) {succ[taskA]->push_back(taskB); pred[taskB]->push_back(taskA);};

  /**
    @brief Replaces a task header with a primitive task.
    @param indexTask the index of the abstract task to be replaced.
    @param newTask The primitive task passed in, note that it is NOT
    cloned, however this object frees it on destruction, so special care
    must be taken. The aim is to avoid clonings that are not really
    necessary.

    The algorithm does the following.
    1. Invalidates the indexTask entry in the successor and predecessor tables.
    2. Adds newTask to the task list, an entry is created in every table for
    the new task.
    3. The successors and predecessors of indexTask are added to newTask.
    4. added and deleted store the data needed to later undo the
    changes. Both vectors must be reserved before the call.
  */
   void replacePrimitive(int indexTask, PrimitiveTask * newTask, vector<pair<int,bool> > * agenda, vector<pair<bool,pair<int,int> > > * added, vector<pair<bool,pair<int,int> > > * deleted);

  /**
    @brief Replaces a task header with a task network.
    Merging the task network automatically
    moves indices and assigns links.
    @param indexTask The index of the TaskHeader we want to replace.
    @param newTN the new task network to put in place of indexTask.
  */
   void replaceTN(int indexTask, TaskNetwork * newTN, vector<pair<int, bool> > * agenda, vector<pair<bool,pair<int,int> > > * added, vector<pair<bool,pair<int,int> > > * deleted);

   /**
     @brief this is the inverse function of the replace of primitive and compound tasks. Undoes
     the last substitution in the task network.
    */
   void undoReplace(int oldsize, vector<pair<bool,pair<int,int> > > * lAdded, vector<pair<bool,pair<int,int> > > * lDeleted);

  /**
    @brief Returns the number of nodes in the task matrix
  */
  inline int getNumOfNodes(void) const {return tasklist.size();};

  /**
    @brief prints the adjacency matrix
  */
  void print(ostream * os, int indent=0);

  void print(ostream * out, int tid, int nindent) const;

  void print(ostream * out, int tid, int nindent);

  void print(ostream * out, int id_root, int id_limit, int nindent) const;

  bool hasThisSuccesor(int id_root, int s) const;

  vector <int> getConvergenceNodes(int id_root, int id_limit) const;

  int getLastConvergenceNode(int id_root, int id_limit) const;

  bool isFirstSuccesor(int i, vector<int> convergence_nodes) const;

  bool allFathersPrinted(int tid) const;

  void printArc(ostream *out, int origin, int destiny, int nindent);

  void toxml(ostream * os, bool primitives = true, bool compound=false, bool inlines=false) const;

  void toxml(XmlWriter * writer, bool primitives= true, bool compound=false, bool inlines=false) const;

  void printConstraints(int nindent, ostream * out) const;

  void printUnifyTask(const char * name, const vector<Term *> * args, ostream * out) const;

  void printAgenda(ostream * out, int nindent, const vector<pair<int,bool> > * agenda) const;

  void printDebug(ostream * out) const;

  /**
    @brief Creates an agenda from this task network
    For the algorithm to work, leave the default arguments on the
    first call.
  */
  int initializeAgenda(vector<pair<int,bool> > * agenda, int node) const;

  /**
    @brief Makes an exact copy of the task network.
    The copy must not share data structure memory with this.
  */
  TaskNetwork * clone(void) const;

  virtual pkey getTermId(const char * name) const;

  bool hasTerm(int id) const;

  virtual void renameVars(Unifier * u, VUndo * undo);

  inline intvit getPredBegin(int pos) const {return pred[pos]->begin();};

  inline intvit getPredEnd(int pos) const {return pred[pos]->end();};

  inline intvit getSuccBegin(int pos) const {return succ[pos]->begin();};

  inline intvit getSuccEnd(int pos) const {return succ[pos]->end();};

  inline intvrcit getSuccRBegin(int pos) const {return succ[pos]->rbegin();};

  inline intvrcit getSuccREnd(int pos) const {return succ[pos]->rend();};

  tasklistcit searchLabel(const char * l, tasklistcit b, tasklistcit e) const;

  /** checks whether all the taskheaders contained in the task network are
   reachable, that is, there is at least one action that allows performing them.
   changes indicates that changes have been made to the task network.
   \param err the stream to which error messages will be generated in case
   some element is not well defined.
  */
  bool isWellDefined(ostream * err, bool * changes) const;


  /** Removes the last n elements from the task network.
   Useful when we know the pointers the rest of the elements of
   that vector point to have been deleted elsewhere.
   (Internal use)
   \param n the number of elements to remove from the tail
  */
  void clearLast(int n) {tasklist.erase(tasklist.end() -n, tasklist.end());};


  /*!
   * Returns whether task e must be executed immediately after
   * the execution of its predecessors.
   * \param index of the task
   */
  inline int isInmediate(int index) const {return inmediate[index];};

  /*!
   * Sets whether the task is executed immediately after the
   * execution of its predecessors.
   * \param i, the task identifier.
   * \param v true by default
   */
  inline void setInmediate(int i, bool v=true) {inmediate[i] = v;};

  /*!
   * Returns whether task index can be parallelized with respect
   * to the previous task
   * \param index of the task
   */
  inline int isBTTask(int index) const {return backtracking[index];};

  /*!
   * Sets whether the task can be parallelized with respect to the
   * previous task in the task network.
   * \param i, the task identifier.
   * \param v true by default
   */
  inline void setBTTask(int i, bool v=true) {backtracking[i] = v;};

  inline void makeAllBT(void) {fill(backtracking.begin(),backtracking.end(),true);};

  /*!
   * Returns true if the task with index a must be executed
   * before b in the task network.
   * \param a the index of the first task
   * \param b the index of the second task
   */
  bool before(int a, int b) const;

  /**
   * Returns the index associated with the task in the task network.
   * @param t the task to look for.
   * @return -1 if it is not found
   */
  int getIndexOf(const Task * t) const;

  /*
   * Adds new temporal restrictions on all the tasks of the task network.
   * @param v The restrictions to add.
   */
  void addTConstraint(TCTR & v);

  /**
   * Do not call this function unless you know what you are doing.
   * This function restores the task network to the state in which it had
   * n elements.
   * This function is called from the undo
   */
  void restoreTo(int n);

  const vector<TCTR> * getTConstraints(int index) const;

  /**
   * List of tasks that are part of the task network.
   * The tasks appearing in this list are not necessarily being used
   * currently in the task network. They may have been replaced in a
   * previous step, in that case they will appear marked as invalid. */
  TaskList tasklist;
  
protected:
  /**
   * This vector keeps the indices of the successors of the i-th task.
   * The indices do not match exactly the ones used in TaskNetwork::tasklist.
   * Index 0 does not correspond to any of the tasks found in
   * TaskNetwork::tasklist, it has a special meaning: the successors of 0 are
   * those tasks that have no predecessor. Thus index 1
   * corresponds to index 0 in TaskNetwork::tasklist
   */
  vector<vector<int> * > succ;
  /**
   * It is the vector of predecessors of a task. It is the inverse of the successor vector
   * see TaskNetwork::pred for more detailed information.
   */
  vector<vector<int> * > pred;
  /**
   * This vector marks the tasks as immediate.
   */
  vector<bool> inmediate;
  /**
   * Tasks marked as invalid (true) in this vector must not be taken
   * into account. They are only kept for efficiency when doing the "undo"
   */
  vector<bool> invalid;
  /**
   * This vector marks tasks as parallelizable or not.
   */
  vector<bool> backtracking;

  /**
   * This vector stores the restrictions on the duration of the tasks of the task network.
   */
  vector<TCTR> tconstraints;
  /**
   * Here the references to the restrictions are stored. If position 0 contains, for example,
   * 1 and 2, it means that tasks with id 1 and 2 of the task network have the restriction indicated in
   * 0
   */
  vector<vector<int> * > constraintref;

private:
  static void printTable(ostream * out, const vector<vector<int> *> * v);

  /**
  * Tells whether the task has already been printed in the PDDL writing process.
  */
  bool * writed;

  /**
  * Tells whether the braces to open and close parallel tasks have been written.
  */
  bool * rightKey;
  bool * leftKey;

  /**
   * This function is used to detect possible errors in the structure of predecessors
   * and successors, it is only used for debugging purposes.
   */
  void comprobarEstructura(void);

};

#endif
