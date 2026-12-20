#include "hpdl/engine/engine.hh"
#include <sstream>
#include <iostream>
#include "hpdl/engine/bridge.hh"
#include "hpdl/common/constants.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/common/termTable.hh"
#include "hpdl/planner/plan.hh"

using namespace std;

Engine * Engine::active_engine = 0;

Engine::Engine(void)
    : api(0), domain(0), problem(0), termtable(0), plan(0), current(0),
      err_stream(&cerr), idCounter(0), prev_active(0)
{
    prev_active = active_engine;
    active_engine = this;

    // La tabla de terminos y el modelo son de la sesion; el adaptador de
    // parsing trabaja sobre ellos y solo presta los punteros (ver PAPI).
    termtable = new TermTable();
    api = new PAPI(termtable);
    api->setEngine(this);
}

Engine::~Engine(void)
{
    current = 0;

    // El modelo se destruye con el PAPI y la tabla de terminos aun vivos: los
    // destructores de literales y parametros (ParameterContainer) resuelven la
    // termtable a traves del puente de la sesion (parser_api / active_engine).
    if (problem) {
        delete problem;
        problem = 0;
    }
    if (domain) {
        delete domain;
        domain = 0;
    }
    if (api) {
        api->setEngine(0);
        delete api;
        api = 0;
    }
    if (termtable) {
        delete termtable;
        termtable = 0;
    }
    // El Plan no se libera aqui: su destructor (StackNode -> Task ->
    // ParameterContainer) toca variables que la busqueda ya recolecto en la
    // tabla de terminos. Antes de F1 tampoco se liberaba (el binario salia sin
    // borrarlo); liberar el plan requiere arreglar antes ese uso colgante.
    plan = 0;
    err_stream = &cerr;

    if (active_engine == this)
        active_engine = prev_active;
}

void Engine::activate(void)
{
    if (active_engine == this)
        return;
    prev_active = active_engine;
    active_engine = this;
}

bool Engine::loadDomain(const char * domainfile, bool fast)
{
    activate();
    bool r = api->parse_domain(domainfile, fast);
    adopt();
    return r;
}

bool Engine::loadProblem(const char * problemfile, bool fast)
{
    activate();
    bool r = api->parse_problem(problemfile, fast);
    adopt();
    return r;
}

bool Engine::parse(const char * domainfile, const char * problemfile, bool fast)
{
    activate();
    bool r = api->parse(domainfile, problemfile, fast);
    adopt();
    return r;
}

void Engine::adopt(void)
{
    domain = api->domain;
    problem = api->problem;
    termtable = api->termtable;
}

bool Engine::hasErrors(void) const
{
    return api && api->errors;
}

void Engine::setErrorStream(ostream * os)
{
    err_stream = os ? os : &cerr;
}

Plan * Engine::createPlan(void)
{
    // Un Plan por sesion; si ya existe se devuelve (no se libera el anterior
    // por el mismo motivo que en ~Engine: su destructor toca variables ya
    // recolectadas de la tabla de terminos).
    if (!plan && domain && problem) {
        activate();
        plan = new Plan(domain, problem);
        plan->setTermTable(termtable);
    }
    return plan;
}

/**************************************************************
********** Resolucion sobre la sesion activa (puente) *********
***************************************************************/

PAPI * Engine::apiOfActive(void)
{
    Engine * e = active_engine;
    return e ? e->api : 0;
}

ostream * Engine::errStreamOfActive(void)
{
    Engine * e = active_engine;
    return e ? e->err_stream : &cerr;
}

int & Engine::idOfActive(void)
{
    static int detached_ids = 0;
    Engine * e = active_engine;
    return e ? e->idCounter : detached_ids;
}

Plan * Engine::planOfActive(void)
{
    Engine * e = active_engine;
    return e ? e->current : 0;
}

/**************************************************************
********************** Puente F1 ******************************
***************************************************************/

ostream & ErrStreamRef::operator*(void) const
{
    return *Engine::errStreamOfActive();
}

ostream * ErrStreamRef::operator->(void) const
{
    return Engine::errStreamOfActive();
}

ErrStreamRef::operator ostream *(void) const
{
    return Engine::errStreamOfActive();
}

ErrStreamRef & ErrStreamRef::operator=(ostream * os)
{
    Engine * e = Engine::active();
    if (e)
        e->setErrorStream(os);
    return *this;
}

int CounterRef::operator++(int)
{
    return Engine::idOfActive()++;
}

int CounterRef::operator++(void)
{
    return ++Engine::idOfActive();
}

CounterRef & CounterRef::operator=(int v)
{
    Engine::idOfActive() = v;
    return *this;
}

CounterRef::operator int(void) const
{
    return Engine::idOfActive();
}

PAPI * ParserApiRef::operator->(void) const
{
    return Engine::apiOfActive();
}

ParserApiRef::operator PAPI *(void) const
{
    return Engine::apiOfActive();
}

Plan * PlanRef::operator->(void) const
{
    return Engine::planOfActive();
}

PlanRef::operator Plan *(void) const
{
    return Engine::planOfActive();
}

PlanRef & PlanRef::operator=(Plan * p)
{
    Engine * e = Engine::active();
    if (e)
        e->setCurrentPlan(p);
    return *this;
}

ErrStreamRef errflow;
CounterRef idCounter;
ParserApiRef parser_api;
PlanRef current_plan;
