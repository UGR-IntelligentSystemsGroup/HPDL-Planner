#ifndef TERMTABLE_H
#define TERMTABLE_H

#include "core/common/constants.hh"
#include <string>
#include "core/common/term.hh"
#include "core/common/unifiable.hh"

using namespace std;

class VariableSymbol;
class ConstantSymbol;

typedef pair<int,float> pkey;
typedef vector<ConstantSymbol *> constantTable;
typedef vector<VariableSymbol *> varTable;

// upper limit of garbage variables that may exist
// in the variable table
extern int LIMIT_GARBAGE;

template<class T1, class T2>
struct PrintPair{
    PrintPair(ostream * os) {out = os;};
    void operator()(const pair<T1,T2> & element){
	*out << "(" << element.first << "," << element.second << ")" << endl;
    }
    ostream * out;
};

/**
 * This class stores the information needed to manage both the
 * variables and the constants that are being used during the planning
 * process.
 */
class TermTable
{
    public:

        ~TermTable(void) {eraseAll();};

        pkey addVariable(VariableSymbol * v);

        pkey addConstant(const char * name);

	pkey addConstant(ConstantSymbol * c);

        inline VariableSymbol * getVariable(const pkey &k) {return variables[-2 -(k.first)];};

        inline VariableSymbol * getVariable(int index) {return variables[-2 -(index)];};

        inline ConstantSymbol * getConstant(const pkey &k) {return constants[k.first];};

        inline ConstantSymbol * getConstant(int index) {return constants[index];};

	inline Term * getTerm(int id) {if(id >= 0){return (Term *) getConstant(id);} else if(id < -1){ return (Term *) getVariable(id);} else return 0;};
	
	inline Term * getTerm(const pkey &k) {return getTerm(k.first);};

	// returns null if it is not found
        ConstantSymbol * getConstantFromName(const char * name);

        inline bool isVariable(const pkey &k) {return k.first < -2;};

        inline bool isConstant(const pkey &k) {return k.first >= 0;};

        inline bool isNumber(const pkey &k) {return k.first == -1;};
 
        /** Session that owns the constants/variables kept here. */
        Engine * engine;

        TermTable(Engine * e = 0) : engine(e) {};

        void print(ostream * out ) const;

        void print(const pkey &key, ostream * out, int nindent=0 ) const;

	/**
	 * Launches the garbage collector against the term table.
	 * The term table accumulates variables as the plan advances.
	 * When a backtracking is performed the variables are not removed automatically
	 * unless the garbage collector is launched. The idea is not to perform unnecessary
	 * operations.
	 * @param index Index of the variable table from which everything will be removed.
	 */
	void performGarbageCollection(int index);

        // I keep the data structures open so that they can be accessed
        // in the most convenient way possible. 
        // but WATCH OUT, special care must be taken with how modifications
        // are made on them.
        // this vector is used to keep references to the (constants)
        constantTable constants;
        // and this one to the variables
        varTable variables;

protected:
        void eraseAll(void);
};

#endif
