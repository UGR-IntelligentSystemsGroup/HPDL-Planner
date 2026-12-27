#ifndef FORALLEFFECT_H
#define FORALLEFFECT_H

#include "core/common/constants.hh"
#include <assert.h>
#include "core/lang/effects/effect.hh"
#include "core/planner/state.hh"
#include "core/common/header.hh"
#include "core/unify/unifierTable.hh"

using namespace std;

class State;

class ForallEffect : public Effect, public ParameterContainer
{
    public:

        /**
          @brief Constructor.
         */
        ForallEffect(Engine * e, Effect *eff);

        ForallEffect(Engine * e, Effect *eff, const KeyList * p);

	ForallEffect(Engine * e, const ForallEffect * g);

	explicit ForallEffect(Engine * e = 0);

        /**
          @brief Returns the goal of the forall.
         */
        inline Effect * getEffect() const {return effect;};

        /**
          @brief Edits the goal of the forall.
          @param g the new goal.
         */
        inline void setEffect(Effect * e) {effect = e;};

        /**
          @brief Destructor
         */
        virtual ~ForallEffect() {if(effect) delete effect;};

        virtual bool isForallEffect(void) const {return true;};

        /**
          @brief makes an exact copy to this.
         */
        virtual Expression * clone(void) const;

        /**
          @brief Prints the contents of the object.
          @param indent the number of spaces to leave before the string.
          @param os An output stream, standard output by default.
         */
        virtual void print(ostream * os, int indent=0) const;

        virtual void vcprint(ostream * os, int indent=0) const {print(os,indent);};

        virtual void toxml(XmlWriter * writer) const;

	virtual void vctoxml(XmlWriter * w) const {toxml(w);};

        virtual pkey getTermId(const char * name) const;

        bool hasTerm(int id) const;

        void renameVars(Unifier * u, VUndo * undo);

	virtual bool apply(State *sta, VUndo * undo, Unifier * uf);

	virtual bool provides(const Literal *) const;

    protected:

        Effect * effect;         /**< @brief Goal that all objects in a state must satisfy
                              that have the same types as the parameters of the forall */

	bool assertl(State * sta, VUndo * u, Unifier * context, int pos, Unifier * uf);

};

#endif
