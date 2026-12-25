#ifndef CONTAINEREFFECT_HH
#define CONTAINEREFFECT_HH

#include "core/lang/effects/effect.hh"

using namespace std;

/**
  * @author  Oscar
  * @description This class represents the base for all possible goals of the planner.
*/

class ContainerEffect : public Effect 
{
    public:
	ContainerEffect(Engine * e, const ContainerEffect * o) : SessionObject(e), Effect(e, o) {};
	ContainerEffect(Engine * e = 0) : SessionObject(e), Effect(e) {};
	virtual ~ContainerEffect(void) {};

        virtual void addEffect(const Effect * e) = 0;
        virtual void addEffectByRef(Effect * e) = 0;
};

#endif

