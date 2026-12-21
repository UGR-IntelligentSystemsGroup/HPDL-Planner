#include "hpdl/parser/papi.hh"
#include <string>
#include <sstream>
#include "hpdl/parser/hpdl/MyLexer.hh"
#include "hpdl/engine/engine.hh"
#include "hpdl/domain/problem.hh"
#include "hpdl/domain/domain.hh"

char ver_str[] = ""
"\nSiadex Planner\nOscar García, Luis Castillo, Juan Fdez-Olivares\n\n"
"Parsing process: Ignacio Vellido\n";

// Matriz para hacer transformaciones temporales.
int TU_Transform[6] = {1,60,3600,86400,31536000,60};

extern int yyparse(Engine * engine, PAPI * papi);

// el objeto que contiene el analizador lexico (lo usa la gramatica generada)
MyLexer * lexer=0;

PAPI::PAPI(TermTable * shared_termtable)
{
    lexer =0;
    domain = 0;
    problem = 0;
    engine = 0;
    if(shared_termtable){
        termtable = shared_termtable;
        ownsModel = false;
    }
    else {
        termtable = new TermTable();
        ownsModel = true;
    }
    this->errors = false;
    fileid=-1;
    srand((unsigned int)time(0));
    ostr = 0;
    n_problem_errors=0;
    n_problem_warnings=0;
    n_domain_errors=0;
    n_domain_warnings=0;
    hddlInput=true;
    hddlDomain=false;
    loaders = ModelLoaders::create(hddlInput);
};

bool PAPI::parse(const char * domainfile, const char * problemfile, bool fast)
{
    setFastMode(fast);
    domain=loadDomain(domainfile);
    if(domain && !this->errors){
    problem=loadProblem(problemfile);
    }
    if(domain && problem && !this->errors) {
    if(!fast) {
        *errStream() << "( ----- ) Performing reachability test." << endl;
        tasktablecit i, e = domain->getEndTask();
        for(i = domain->getBeginTask(); i != e; i++)
        (*i).second->isReachable(errStream());
        *errStream() << "( ----- )" << endl;
    }
    return true;
    }
    return false;
};

bool PAPI::parse_domain(const char * domainfile, bool fast)
{
    setFastMode(fast);
    domain=loadDomain(domainfile);
    if(domain && !this->errors)
    return true;
    else
    return false;
};

bool PAPI::parse_problem(const char * problemfile, bool fast)
{
    setFastMode(fast);
    if(domain){
    problem=loadProblem(problemfile);
    }
    if(domain && problem && !this->errors)
    return true;
    else
    return false;
};

bool PAPI::parse(istream * domainfile, istream * problemfile, bool fast)
{
    setFastMode(fast);
    domain=loadDomain(domainfile,"domain");
    if(domain && !this->errors){
    problem =loadProblem(problemfile,"problem");
    }
    if(domain && problem && !this->errors)
    {
    if(!fast) {
        *errStream() << "( ----- ) Performing reachability test." << endl;
        tasktablecit i, e = domain->getEndTask();
        for(i = domain->getBeginTask(); i != e; i++)
        (*i).second->isReachable(errStream());
        *errStream() << "( ----- )" << endl;
    }
    return true;
    }
    else return false;
}

PAPI::~PAPI(void)
{
    if(lexer)
    delete lexer;
    lexer = 0;
    if(ownsModel){
        if(problem)
        delete problem;
        if(domain)
        delete domain;
        if(termtable)
        delete termtable;
    }
    if(ostr)
    delete ostr;
    ModelLoaders::destroy(loaders);
    loaders = 0;
};

ifstream * openfile(const char * fileName)
{
    assert(fileName != NULL);
    //*errStream() << "Loading file: " << fileName << "...\n";
    ifstream * tmp = new ifstream();
    tmp->open(fileName,ios::in);
    if(!tmp->is_open())
    {
        std::cerr << "Unable to open file: " << fileName << "\n";
    return 0;
    }
    return tmp;
}

ofstream * openwfile(const char * fileName)
{
    assert(fileName != NULL);
    // *errStream() << "Loading file: " << fileName << "...\n";
    ofstream * tmp = new ofstream();
    tmp->open(fileName,ios::out);
    if(!tmp->is_open())
    {
        std::cerr << "Unable to open file: " << fileName << "\n";
    return 0;
    }
    return tmp;
}

/*!
 * Carga del dominio. Es aqui donde se elige el frontend: se lee el fichero, se
 * mira su estructura y, si es HDDL, lo compila el frontend nativo
 * (hddl::loadDomain) sobre el mismo objeto Domain; en otro caso se parsea con
 * la gramatica HPDL. El resto del programa no sabe de que lenguaje venia.
 */
Domain * PAPI::loadDomain(const char * domainfile)
{
    domain= 0;

    std::string text;
    if(!hddl::readWholeFile(domainfile,&text)){
        *errStream() << "Unable to open file: " << domainfile << "\n";
        this->errors = true;
        return domain;
    }

    // Frontend selection lives in the loader registry: the first adapter
    // that claims the text loads it (HDDL native, then bison HPDL).
    ModelLoader * loader = loaders ? loaders->select(text) : 0;
    if(loader){
        Domain * loaded = 0;
        loader->loadDomain(this, text, domainfile, &loaded);
        domain = loaded;
        return domain;
    }

    istringstream flow(text);
    return loadDomain(&flow,domainfile);
}

Domain * PAPI::loadDomain(istream * flow, const char * debugname)
{
    lexer = new MyLexer(flow,errStream(),engine);
    lexer->setFileName(debugname);
    fileid = files.size();
    files.push_back(debugname);
    domain = new Domain(engine);

    if(yyparse(engine, this) || lexer->getErrors()){
    this->errors = true;
    }

    n_domain_warnings = lexer->getWarnings();
    n_domain_errors = lexer->getErrors();

    if(getNDomainErrors() || getNDomainWarnings()){
    *errStream() << "################################################################################" << endl;
        *errStream() << getNDomainErrors() << " errors " << getNDomainWarnings() << " warnings parsing domain file: " << debugname << endl;
    *errStream() << "--------------------------------------------------------------------------------" << endl;
    }
    delete lexer;
    lexer = 0;
    return domain ;
}

Problem * PAPI::loadProblem(const char * problemfile)
{
    problem = 0;

    std::string text;
    if(!hddl::readWholeFile(problemfile,&text)){
        *errStream() << "Unable to open file: " << problemfile << "\n";
        this->errors =true;
        return problem;
    }

    ModelLoader * loader = loaders ? loaders->select(text) : 0;
    if(loader){
        Problem * loaded = 0;
        loader->loadProblem(this, text, problemfile, &loaded);
        problem = loaded;
        return problem;
    }

    istringstream flow(text);
    return loadProblem(&flow,problemfile);
}

Problem * PAPI::loadProblem(istream * flow, const char * debugname){
    lexer = new MyLexer(flow,errStream(),engine);
    lexer->setFileName(debugname);
    fileid = files.size();
    files.push_back(debugname);
    problem = new Problem(domain);


    if(yyparse(engine, this) || lexer->getErrors()){
    this->errors = true;
    }

    n_problem_warnings = lexer->getWarnings();
    n_problem_errors = lexer->getErrors();

    if(getNProblemErrors() || getNProblemWarnings()){
    *errStream() << "################################################################################" << endl;
        *errStream() << getNProblemErrors() << " errors " << getNProblemWarnings() << " warnings parsing problem file: " << debugname << endl;
    *errStream() << "--------------------------------------------------------------------------------" << endl;
    }

    delete lexer;
    lexer = 0;
    return problem;
}

void PAPI::recordFile(const std::string & name)
{
    fileid = (int) files.size();
    files.push_back(name);
}

ostream * PAPI::errStream(void)
{
    return engine ? engine->err() : &cerr;
}

Domain * PAPI::parseDomainText(const std::string & text, const std::string & origin)
{
    istringstream flow(text);
    return loadDomain(&flow, origin.c_str());
}

Problem * PAPI::parseProblemText(const std::string & text, const std::string & origin)
{
    istringstream flow(text);
    return loadProblem(&flow, origin.c_str());
}

const char * PAPI::ver(void) const
{
    return ver_str;
};

const char * PAPI::version(void)
{
    return ver_str;
};

void PAPI::resetOutStream(void){
    if(ostr)
    delete ostr;
    ostr = new ostringstream();
    if(engine)
        engine->setErrorStream(ostr);
};

const char * PAPI::readOutStream(void){
    if(ostr)
    return ostr->str().c_str();
    else return 0;
};

const char * PAPI::getTFormat(void)const {
    if(problem)
    return problem->TFORMAT.c_str();
    else
    return domain->TFORMAT.c_str();
}

time_t PAPI::getTStart(void) const {
    if(problem)
    return problem->FLAG_TIME_START;
    else
    return domain->FLAG_TIME_START;
}

TimeUnit PAPI::getTUnit(void) const {
    if(problem)
    return problem->FLAG_TIME_UNIT;
    else
    return domain->FLAG_TIME_UNIT;
}

void PAPI::setFlagTUnit(TimeUnit tu){
    if(problem)
    problem->FLAG_TIME_UNIT = tu;
    else
    domain->FLAG_TIME_UNIT = tu;
}

void PAPI::setTFormat(string s){
    if(problem)
    problem->TFORMAT = s;
    else
    domain->TFORMAT = s;
}

void PAPI::setMTHorizon(int t){
    if(problem)
    problem->MAX_THORIZON = t;
    else
    domain->MAX_THORIZON = t;
}

void PAPI::setRTHorizon(int t){
    if(problem)
    problem->REL_THORIZON = t;
    else
    domain->REL_THORIZON = t;
}

void PAPI::setTStart(time_t t){
    if(problem)
    problem->FLAG_TIME_START = t;
    else
    domain->FLAG_TIME_START = t;
};

string TimeUnit2String(const TimeUnit t){
    switch(t){
    case TU_MINUTES:
        return "minutes";
    case TU_HOURS:
        return "hours";
    case TU_SECONDS:
        return "seconds";
    case TU_YEARS:
        return "years";
    case TU_MONTHS:
        return "months";
    case TU_DAYS:
        return "days";
    case TU_UNDEFINED:
        return "minutes";
    }
    return "";
};

