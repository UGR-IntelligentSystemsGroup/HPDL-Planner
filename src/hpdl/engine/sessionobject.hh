#ifndef HPDL_ENGINE_SESSIONOBJECT_HH
#define HPDL_ENGINE_SESSIONOBJECT_HH

#include <ostream>
#include "hpdl/engine/engine.hh"

/**
 * Base for the objects that belong to one planner session (Engine).
 *
 * Every model, goal, effect, undo or planner object carries a pointer to the
 * Engine that owns it, so no lookup goes through a process-wide "active
 * session". Two Engine instances can therefore coexist and even solve
 * different problems in the same process.
 *
 * The inheritance is virtual on purpose: the model has diamonds (a Task is
 * an Expression and a Header, a LiteralGoal is a Goal and a Literal...) so
 * each object must end up with exactly one Engine pointer. Because of that,
 * the most derived class constructor is the one that initialises this base
 * (SessionObject(engine)); the intermediate ones only forward the pointer.
 */
class SessionObject {
    public:
        explicit SessionObject(Engine * e = 0) : engine(e) {}
        virtual ~SessionObject(void) {}

        /** Session this object belongs to (0 only before it is attached). */
        Engine * getEngine(void) const { return engine; }

        void setEngine(Engine * e) { engine = e; }

        /** Error stream of the owning session (std::cerr when there is none). */
        std::ostream * errStream(void) const {
            return (engine && engine->err()) ? engine->err() : &std::cerr;
        }

    protected:
        Engine * engine;
};

#endif
