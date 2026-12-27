#ifndef STATE_HH
#define STATE_HH

#include "core/lang/literal.hh"
#include "core/unify/unifier.hh"
#include "core/lang/goals/goal.hh"
#include "core/common/termTable.hh"

using namespace std;

typedef pair<iscit, iscit> ISTable_range;
typedef pair<isit, isit> ISTable_mrange;

class State
{
public:
  /**
   * @brief Adds a predicate to the table. It does not copy, it only assigns the pointer, be careful with this
   * @param symbol the literal to add.
   * @return true if assigned correctly. False otherwise (that is, if it already exists)
   */
  isit addLiteral(Literal * symbol);


  /**
   * @brief Returns the iterators needed to traverse the predicates with
   * a given name (key).
   * @description There may be several predicates with the same name but a different
   * number of arguments. This function is used to traverse them.
   * @return the range.
   */
  ISTable_range getRange(int id) const;

  inline ISTable_mrange getModificableRange(int id) {return Literaltable.equal_range(id);};



  inline iscit getBeginLiteral(void) const {return Literaltable.begin();};
  inline iscit getEndLiteral(void) const {return Literaltable.end();};





  /**
   * @brief Deletes the element pointed to by the iterator.
   * @param it The iterator
   * @return true on failure, false otherwise
   */
  inline void deleteLiteral(isit it) {Literaltable.erase(it);};

  /**
   * @brief Returns the number of elements in the predicate table
   */
  inline int size(void) {return Literaltable.size();}


  /**
   * @brief Prints the state to the output passed as argument.
   */
  void print(ostream *) const;

  /**
   * @brief Deletes all the elements of the predicate table (state)
   */
  void deleteAll(void);

  virtual ~State(void);

  /**
    Beware, do not modify the structure if you do not know exactly
    what you are doing!!
  */
  inline ISTable * getLiteralTable(void) {return &Literaltable;};

  /**
   * Makes a clone of this object
   **/
  State * clone(void) const;

protected:

  ISTable Literaltable;

};

#endif
