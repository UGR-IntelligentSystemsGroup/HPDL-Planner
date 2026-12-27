#ifndef VARIABLESYMBOL_HH
#define VARIABLESYMBOL_HH

using namespace std;

#include "core/common/constants.hh"
#include <string>
#include "core/common/term.hh"
#include "core/common/constantsymbol.hh"
#include "core/undo/undoChangeValue.hh"
#include "core/undo/undoChangeType.hh"

/**
 * Variable symbol. 
 * Variables are symbols that are decided at planning time
 * after performing a unification.
 */
class VariableSymbol: public Term, public TypeChangeable {
    public:
        /**
          @brief Constructor
          @param s1: Name of the symbol.
          */
        VariableSymbol(Engine * e, int id, int mid) : SessionObject(e), Term(e, id) {metaid = mid;};

        VariableSymbol(Engine * e, int id, int mid, const vctype * v) : SessionObject(e), Term(e, id, v) {metaid = mid;};

        VariableSymbol(Engine * e, const VariableSymbol * other) : SessionObject(e), Term(e, other) {metaid = other->getMetaId();};

        VariableSymbol(Engine * e = 0) : SessionObject(e), Term(e) {metaid=-1;};

        virtual const char * getName(void) const;

        virtual void setName(const char * n);

        virtual ~VariableSymbol() {for_each(references.begin(),references.end(),Delete<UndoChangeValue>());};

        virtual bool isVariable(void) const {return true;};

        /**
          @brief Returns a duplicate of the variable
          */
        virtual Term * clone(void) const;

        /**
          @brief Prints the description of the variable to a stream, standard output by default 
          */
        virtual void print(ostream * os, int indent=0) const;

        virtual void toxml(XmlWriter * writer) const;

        inline void addReference(UndoChangeValue * ref) {references.push_back(ref);};

        inline bool hasReference(const ValueChangeable * ptr) {return references.end() != find_if(references.begin(),references.end(),[ptr](UndoChangeValue * r){return r->hasTarget(ptr);});}

        inline bool hasReference2(UndoChangeValue * ptr) {return references.end() != find(references.begin(),references.end(),ptr);}

        inline void removeReference(const ValueChangeable * ptr) {references.erase(remove_if(references.begin(),references.end(),[ptr](UndoChangeValue * r){return r->hasTarget(ptr);}),references.end());};

        void printReferences(ostream * os) const {
            referencescit i, e;
            e = references.end();
            for(i = references.begin(); i != e; i++) {
                (*i)->print(os);
                *os << " ";
            }
        }

        /**
          I leave the structure open for convenience, !! Be careful with what you do !!
         **/
        VReferences references;

        inline int getMetaId(void) const {return metaid;};

        inline void setMetaId(int i) {metaid = i;};

        virtual vctype * getTypeRef(void) {return &types;};

    protected:
        int metaid;

};

#endif
