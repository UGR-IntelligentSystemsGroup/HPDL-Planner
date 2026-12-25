#ifndef UNIFIERTABLE_H
#define UNIFIERTABLE_H

#include "core/common/constants.hh"
#include <iostream>
#include <vector>
#include <algorithm>
#include "core/unify/unifier.hh"

using namespace std;

typedef vector<Unifier *> unifierTable;
typedef unifierTable::const_iterator unifiercit;
typedef unifierTable::iterator unifierit;

class UnifierTable 
{

    protected:
        unifierTable utable; /**< @brief Vector of Substitutions*/

    public: 
	/**
	 * @brief Default constructor.
	 */
	UnifierTable();

	/**
	 * @brief Copy constructor.
	 */
	UnifierTable(const UnifierTable * o);

        /**
          @brief Destructor
         */  
        ~UnifierTable();

        /**
          @brief Adds a Unifier to the unifier table
          @param uni: Unifier that we will add to the unifier table
         */
        inline void addUnifier(Unifier * uni) {utable.push_back(uni);};

        /**
           @brief iterator to the first element to traverse the structure.
        */
        inline unifierit getUnifierBegin(void) {return utable.begin();};

        /**
           @brief iterator one past the last element to traverse the structure.
        */
        inline unifierit getUnifierEnd(void) {return utable.end();};

        inline Unifier * getback(void) {Unifier * u = utable.back(); utable.pop_back(); return u;};

	/**
	 * Deletes the unifier at position pos.
	 * /param pos the position to erase
	 */
        void erase(int pos) {unifierit i = utable.begin() + pos; Unifier * u = (*i); utable.erase(i); delete u;};

	/**
	 * Deletes all the unifiers
	 */
        void eraseAll(void);

        Unifier *  getUnifierAt(int pos) {unifierit i = utable.begin() + pos; return (*i);};
        
        /**
            @brief Given an iterator lower than getUnifierEnd() returns its associated object
        */
        inline const Unifier * getUnifier(unifierit i) {return (*i);}; 

        /**
            @brief adds the unifiers of ut to this. Ut is left without unifiers in the process.
        */
        void addUnifiers(UnifierTable * t);

        /**
            @brief Function for internal use, do not call directly
        */
        inline void clearUnifiers(void) {utable.clear();};

        inline bool isEmpty(void) {return utable.empty();};

        void print(ostream * os) const;

        inline int countUnifiers(void) {return utable.size();};

	// Removes every element of the unifier table except the first one
	void cut(void);
};

#endif
