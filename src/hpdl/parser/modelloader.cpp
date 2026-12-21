/**
 * ModelLoader adapters (input port).
 *
 *  - HddlLoader : native HDDL frontend (hddl::loadDomain / hddl::loadProblem)
 *  - HpdlLoader : bison/flex HPDL frontend (the historical parser)
 *
 * PAPI::loadDomain/loadProblem no longer branch on hddl::looksLike: they read
 * the file and ask the registry which loader claims the text. Selection is
 * behaviour-identical to the old hardcoded branch: the HDDL adapter only
 * accepts texts hddl::looksLike recognises, and the HPDL adapter accepts
 * everything else.
 */
#include "hpdl/parser/modelloader.hh"
#include "hpdl/parser/papi.hh"
#include "hpdl/parser/hddl/hddl.hh"
#include "hpdl/domain/domain.hh"
#include "hpdl/domain/problem.hh"

using namespace std;

bool HddlLoader::accepts(const string & text) const
{
    return hddl::looksLike(text);
}

void HddlLoader::loadDomain(PAPI * papi, const string & text,
                            const string & origin, Domain ** out)
{
    papi->recordFile(origin);
    Domain * domain = new Domain(papi->engine);
    papi->setDomain(domain);
    papi->setHddlDomain(true);
    hddl::Diagnostics diag(papi->errStream());
    hddl::loadDomain(text, origin, domain, &diag, &papi->getHddlInfo());
    papi->setDomainCounters(diag.errors, diag.warnings);
    if (diag.errors) {
        papi->markErrors();
        ostream & err = *papi->errStream();
        err << "################################################################################" << endl;
        err << diag.errors << " errors " << diag.warnings
            << " warnings parsing domain file: " << origin << endl;
        err << "--------------------------------------------------------------------------------" << endl;
    }
    *out = domain;
}

void HddlLoader::loadProblem(PAPI * papi, const string & text,
                             const string & origin, Problem ** out)
{
    papi->recordFile(origin);
    Problem * problem = new Problem(papi->getModifiableDomain());
    papi->setProblem(problem);
    hddl::Diagnostics diag(papi->errStream());
    hddl::loadProblem(text, origin, problem, &diag, papi->getHddlInfo());
    papi->setProblemCounters(diag.errors, diag.warnings);
    if (diag.errors) {
        papi->markErrors();
        ostream & err = *papi->errStream();
        err << "################################################################################" << endl;
        err << diag.errors << " errors " << diag.warnings
            << " warnings parsing problem file: " << origin << endl;
        err << "--------------------------------------------------------------------------------" << endl;
    }
    *out = problem;
}

void HpdlLoader::loadDomain(PAPI * papi, const string & text,
                            const string & origin, Domain ** out)
{
    *out = papi->parseDomainText(text, origin);
}

void HpdlLoader::loadProblem(PAPI * papi, const string & text,
                             const string & origin, Problem ** out)
{
    *out = papi->parseProblemText(text, origin);
}

ModelLoaderRegistry::~ModelLoaderRegistry(void)
{
    for (size_t i = 0; i < loaders.size(); i++)
        delete loaders[i];
    loaders.clear();
}

ModelLoader * ModelLoaderRegistry::select(const string & text) const
{
    for (size_t i = 0; i < loaders.size(); i++) {
        // setHddlInput(false) skips the HDDL adapter without rebuilding the
        // registry (the ordered list stays the same).
        if (!hddlEnabled && string(loaders[i]->name()) == "hddl")
            continue;
        if (loaders[i]->accepts(text))
            return loaders[i];
    }
    return 0;
}

ModelLoaderRegistry * ModelLoaders::create(bool hddlInput)
{
    ModelLoaderRegistry * r = new ModelLoaderRegistry();
    // Order matters: HDDL first (it only claims HDDL-shaped text), HPDL as
    // the always-accepting fallback.
    r->add(new HddlLoader());
    r->add(new HpdlLoader());
    r->setHddlEnabled(hddlInput);
    return r;
}

void ModelLoaders::destroy(ModelLoaderRegistry * registry)
{
    delete registry;
}
