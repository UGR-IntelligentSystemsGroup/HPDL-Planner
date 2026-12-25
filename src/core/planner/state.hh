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
   * @brief Counts the number of existing predicates with the given name.
   * @param The name of the predicate
   * @return The number of predicates
   */
  int countElements(int id) const;

  /**
   * @brief Returns the iterators needed to traverse the predicates with
   * a given name (key).
   * @description There may be several predicates with the same name but a different
   * number of arguments. This function is used to traverse them.
   * @return the range.
   */
  ISTable_range getRange(int id) const;

  inline ISTable_mrange getModificableRange(int id) {return Literaltable.equal_range(id);};

  /**
   * @brief Returns an iterator to the content of the first predicate.
   * @param range The range returned by the getRange function
   * @see getLiteral
   * @see getRange
   * @return an iterator
   */
  iscit getFirstLiteral(ISTable_range range);

  iscit getEndLiteral(ISTable_range range);

  inline iscit getBeginLiteral(void) const {return Literaltable.begin();};
  inline iscit getEndLiteral(void) const {return Literaltable.end();};

  /**
   * @brief Returns an iterator to the content of the i-th predicate.
   * @param range The range returned by the getRange function
   * @param it, the iterator returned by a previous call to getFirstLiteral or
   * a getNextLiteral
   * @see getLiteral
   * @see getFirstLiteral
   * @see getRange
   * @return an iterator
   */
  iscit getNextLiteral(ISTable_range range, iscit it);

  /**
   * @brief Returns the predicate pointed to by an iterator.
   * @description Special care must be taken not to alter the pointer.
   * The memory is freed by the predicate table.
   * @param it the iterator we want to reference 
   * @see getFirstLiteral
   * @return 0 if there is no predicate, or if it is the last one,
   * otherwise a pointer to it.
   */
  const Literal * getLiteral(iscit it) const;

  /**
   * @brief Non-deterministically returns a predicate from the predicate table that
   * matches the name, if it exists.
   * @description Special care must be taken not to alter the pointer.
   * The memory is freed by the predicate table.
   * @param name the key of the predicate
   * @return 0 if the predicate is not found.
   */
  Literal * getModificableLiteral(int id);

  const Literal * getLiteral(int id) const;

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
   * @brief Prints all the keys of the predicate table.
   */
  void printKeys(ostream *) const;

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

  /*
   * This function does nothing. It just walks over all the elements
   * of the state. It is used to check that the values found
   * in the literal table are correct, and to detect possible faults
   */
  void test(void) const;

  /**
   * Makes a clone of this object
   **/
  State * clone(void) const;

protected:

  ISTable Literaltable;

};

#endif
