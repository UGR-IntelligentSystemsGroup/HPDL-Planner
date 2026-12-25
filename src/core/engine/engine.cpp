#include "core/engine/engine.hh"
#include <sstream>
#include <iostream>
#include "core/engine/sessionobject.hh"
#include "core/common/constants.hh"
#include "input/papi.hh"
#include "core/domain/domain.hh"
#include "core/domain/problem.hh"
#include "core/common/termTable.hh"
#include "core/planner/plan.hh"

using namespace std;

Engine::Engine(void)
    : api(0), domain(0), problem(0), termtable(0), plan(0), current(0),
      err_stream(&cerr), next_id(0)
{
    // The term table and the model belong to the session; the parsing
    // adapter works on them and only lends the pointers (see PAPI).
    termtable = new TermTable(this);
    api = new PAPI(termtable);
    api->setEngine(this);
}

Engine::~Engine(void)
{
    current = 0;

    // The model is destroyed before the term table: the destructors
    // of literals and parameters (ParameterContainer) resolve the termtable
    // through the session of the object itself (SessionObject).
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
    // The Plan is not freed here: its destructor (StackNode -> Task ->
    // ParameterContainer) touches variables that the search already collected in the
    // term table. Before F1 it was not freed either (the binary exited without
    // deleting it); freeing the plan requires fixing that dangling use first.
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
    // One Plan per session; if it already exists it is returned (the previous one is not freed
    // for the same reason as in ~Engine: its destructor touches variables already
    // collected from the term table).
    if (!plan && domain && problem) {
        plan = new Plan(this, domain, problem);
        plan->setTermTable(termtable);
    }
    return plan;
}
