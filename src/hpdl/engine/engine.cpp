#include "hpdl/engine/engine.hh"
#include <sstream>
#include <iostream>
#include "hpdl/engine/sessionobject.hh"
#include "hpdl/common/constants.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/common/termTable.hh"
#include "hpdl/planner/plan.hh"

using namespace std;

Engine::Engine(void)
    : api(0), domain(0), problem(0), termtable(0), plan(0), current(0),
      err_stream(&cerr), next_id(0)
{
    // La tabla de terminos y el modelo son de la sesion; el adaptador de
    // parsing trabaja sobre ellos y solo presta los punteros (ver PAPI).
    termtable = new TermTable(this);
    api = new PAPI(termtable);
    api->setEngine(this);
}

Engine::~Engine(void)
{
    current = 0;

    // El modelo se destruye antes que la tabla de terminos: los destructores
    // de literales y parametros (ParameterContainer) resuelven la termtable a
    // traves de la sesion del propio objeto (SessionObject).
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
    // El Plan no se libera aqui: su destructor (StackNode -> Task ->
    // ParameterContainer) toca variables que la busqueda ya recolecto en la
    // tabla de terminos. Antes de F1 tampoco se liberaba (el binario salia sin
    // borrarlo); liberar el plan requiere arreglar antes ese uso colgante.
    plan = 0;
    if (termtable) {
        delete termtable;
        termtable = 0;
    }
    err_stream = &cerr;
}

Domain * Engine::getDomain(void) const {
    return (api && api->domain) ? api->domain : domain;
}

Problem * Engine::getProblem(void) const {
    return (api && api->problem) ? api->problem : problem;
}

TermTable * Engine::getTermTable(void) const {
    return termtable ? termtable : (api ? api->termtable : 0);
}

bool Engine::loadDomain(const char * domainfile, bool fast)
{
    bool r = api->parse_domain(domainfile, fast);
    adopt();
    return r;
}

bool Engine::loadProblem(const char * problemfile, bool fast)
{
    bool r = api->parse_problem(problemfile, fast);
    adopt();
    return r;
}

bool Engine::parse(const char * domainfile, const char * problemfile, bool fast)
{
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
        plan = new Plan(this, domain, problem);
        plan->setTermTable(termtable);
    }
    return plan;
}
