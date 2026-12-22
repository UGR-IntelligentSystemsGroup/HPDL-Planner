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
 * S�mbolo de variable. 
 * Las variables son s�mbolos que se deciden en tiempo de planificaci�n
 * tras realizar una unificaci�n.
 */
class VariableSymbol: public Term, public TypeChangeable {
    public:
        /**
          @brief Constructor
          @param s1: Nombre del simbolo.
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
          @brief Devuelve un duplicado de la variable
          */
        virtual Term * clone(void) const;

        /**
          @brief Imprime la descripci�n de la variable en un flujo por defecto el est�ndar 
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
          Dejo la estructura abierta por comodidad, �� Cuidado con lo que haces !!
         **/
        VReferences references;

        inline int getMetaId(void) const {return metaid;};

        inline void setMetaId(int i) {metaid = i;};

        virtual vctype * getTypeRef(void) {return &types;};

    protected:
        int metaid;

};

#endif
