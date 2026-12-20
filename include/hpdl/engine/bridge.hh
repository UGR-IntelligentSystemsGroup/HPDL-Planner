#ifndef HPDL_ENGINE_BRIDGE_HH
#define HPDL_ENGINE_BRIDGE_HH

#include <ostream>

class PAPI;
class Plan;
class Engine;

/**
 * Puente F1 entre el nucleo heredado y la sesion activa (Engine).
 *
 * El motor que aun no recibe el Engine por parametro (gramatica bison,
 * plan.cpp, depurador) nombra el estado de la sesion con los identificadores
 * historicos errflow / idCounter / parser_api / current_plan. Estos objetos
 * ya NO guardan estado en variables de modulo: cada uso resuelve contra la
 * sesion activa (Engine::active()). Si no hay sesion activa, los errores van
 * a cerr, el contador devuelve 0 y parser_api / current_plan valen 0.
 *
 * Con una sola sesion activa el puente se comporta como las antiguas globales.
 * El codigo migrado (planner.cpp, Engine, src/py) no usa el puente: recibe o
 * guarda su Engine explicito. Pasar el Engine explicito al nucleo es F2.
 */
class ErrStreamRef {
    public:
        /** *errflow: flujo de errores de la sesion activa. */
        std::ostream & operator*(void) const;
        std::ostream * operator->(void) const;
        /** errflow donde se espera un ostream* (print(errflow), ...). */
        operator std::ostream *(void) const;
        ErrStreamRef & operator=(std::ostream * os);
};

class CounterRef {
    public:
        int operator++(int);
        int operator++(void);
        CounterRef & operator=(int v);
        operator int(void) const;
};

class ParserApiRef {
    public:
        PAPI * operator->(void) const;
        operator PAPI *(void) const;
};

class PlanRef {
    public:
        Plan * operator->(void) const;
        operator Plan *(void) const;
        PlanRef & operator=(Plan * p);
};

extern ErrStreamRef errflow;
extern CounterRef idCounter;
extern ParserApiRef parser_api;
extern PlanRef current_plan;

#endif
