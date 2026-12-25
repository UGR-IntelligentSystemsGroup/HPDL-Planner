#ifndef ANDEFFECT_HH
#define ANDEFFECT_HH

#include "core/common/constants.hh"
#include <vector>
#include "core/lang/containerEffect.hh"
#include "core/unify/unifierTable.hh"
#include "core/common/termTable.hh"

using namespace std;

class AndEffect : public ContainerEffect
{
    public:
	explicit AndEffect(Engine * e = 0) : SessionObject(e), ContainerEffect(e) {};

	AndEffect(Engine * e, const AndEffect * ae);

	inline effectcit getBegin(void) const {return effects.begin();}; 

	inline effectcit getEnd(void) const {return effects.end();}; 

	inline int size(void) const {return effects.size();};

	void clear(void);

	virtual void addEffect(const Effect * g) {assert(g!=0); effects.push_back((Effect *) g->clone());};

	virtual void addEffectByRef(Effect * g) {assert(g!=0); effects.push_back(g);};

	virtual bool isAndEffect(void) {return true;};

	virtual ~AndEffect(void);

	/**
	 * @brief Makes an exact copy of the object.
	 * @description Every heir must implement this method.
	 */
	virtual Expression * clone(void) const;

	/**
	  @brief Prints the object content to the standard output.
	  @param indent the number of spaces to leave before the string.
	  */
	virtual void print(ostream * os,int indent=0) const;

	virtual void toxml(XmlWriter * writer) const;

	virtual bool apply(State *sta, VUndo * undo, Unifier * uf);

	virtual pkey getTermId(const char * name) const;

	bool hasTerm(int id) const;

	virtual void renameVars(Unifier * u, VUndo * undo);

	virtual bool provides(const Literal *) const;

    private:
	vector<Effect *> effects;
};

#endif
