#ifndef UNIFY_HH
#define UNIFY_HH

#include "core/common/constants.hh"
#include "core/common/termTable.hh"

class Engine;

/** This function verifies whether there is unification between two vectors of keys.
 It is asymmetric, that is, the order of the parameters affects the result.
 For unification to happen the type of an element of v1 must be a
 subtype of a type of the element we are comparing it with in v2.
 /param v1 first vector
 /param v2 second vector
 */
bool unify(Engine * engine, const vector<pkey> * v1, const vector<pkey> * v2);
bool unify(Engine * engine, const vector<Term *> * v1, const vector<pkey> * v2);
/** This variant returns a unification table with the substitutions that
 must be applied to perform the unification.
 This unification assumes that the elements of vector v2 are constants or numbers.
 The function does not alter u if there is no correct unification.
 The variable substitutions are of the kind: substitute an element of v1 by an element of v2
 There is no substitution of types.
 If there is any pending substitution in u, on a variable that we are going to use it is applied
 beforehand.
 /param v1 first vector
 /param v2 second vector
 /param u unifier
*/
bool unify(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u);
/** Finally this last variant allows making unifications with a vector v2
 in which variables may exist. Warning! it is less efficient than the previous ones
 and again it is not the same to write unify(v1,v2) as unify(v2,v1), again the elements
 of v1 element by element must be a subtype of the element of v2.
 The function can alter the content of u even if there is no valid unification.
 The type substitutions affect the variables of v2.
 The variable substitutions are of the kind: substitute an element of v1 by an element of v2
 /param v1 first vector
 /param v2 second vector
 /param u unifier
 */
bool unify2(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u);
/** this unification is a bit special. 
 It is assumed that all the elements of v2 are variables.
 If the element of v1 at hand is a constant it must be a subtype of the element of v1.
 If the element of v1 at hand is a variable, the intersection of its types is performed.
 This unification only stores type substitutions in u.
 The type substitutions affect the variables of v1.
 The content of u can be altered even if there is no valid unification.
 /param v1 first vector
 /param v2 second vector
 /param u unifier
 */
bool unify3(const vector<pkey> * v1, const vector<pkey> * v2, Unifier * u);

#endif
