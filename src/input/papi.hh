/**
 * This class defines the API for accessing the parser information from an
 * external program
 */

#ifndef PAPI_HH
#define PAPI_HH

#include "core/common/constants.hh"
#include <iostream>
#include <fstream>
#include <assert.h>
#include <vector>
#include "core/unify/unify.hh"
#include "bindings/python/pythonWrapper.hh"
#include "input/hddl/hddl.hh"
#include "input/modelloader.hh"
class Domain;
class Problem;
class TermTable;
class Engine;

using namespace std;

ifstream * openfile(const char * fileName);
ofstream * openwfile(const char * fileName);

// Time unit handling
enum TimeUnit {TU_SECONDS=0, TU_MINUTES, TU_HOURS, TU_DAYS, TU_MONTHS, TU_YEARS, TU_UNDEFINED};

/**
 * Converts a time unit into a string.
 **/
string TimeUnit2String(const TimeUnit t);

/**
 * Structure that stores the planner and parser API.
 * it contains metainformation essential for the planning process
 * and for parsing.
 * It is a base class from which all the necessary information
 * can be extracted.
**/
class PAPI {
    public:
    /**
    * The class constructor.
    * If a term table is passed, the PAPI uses it borrowed and the model
    * (domain, problem and table) becomes property of the session (Engine);
    * the PAPI does not free it. Without argument it creates its own table and frees everything.
    **/
    explicit PAPI(TermTable * shared_termtable = 0);

    /**
    * The destructor.
    * Frees the memory occupied by the domain and the problem and other
    * data structures
    **/
        virtual ~PAPI(void);

    /**
    * Parses the domain and the problem.
    * @param domainfile The domain file.
    * @param problemfile The problem file.
    * @param fast if true it performs a fast parse, without reachability tests
    * or others.
    * @return true on success, error otherwise.
    **/
        bool parse(const char * domainfile, const char * problemfile, bool fast=false);

    /**
    * Parses the domain and the problem.
    * @param domainfile The domain stream.
    * @param problemfile The problem stream.
    * @param fast if true it performs a fast parse, without reachability tests
    * or others.
    * @return true on success, error otherwise.
    **/
        bool parse(istream * domainfile, istream * problemfile, bool fast=false);

    /**
    * Parses the domain.
    * @param domainfile The domain file.
    * @param fast if true it performs a fast parse, without reachability tests
    * or others.
    * @return true on success, error otherwise.
    **/
        bool parse_domain(const char * domainfile, bool fast=false);

    /**
    * Parses the problem.
    * It is necessary that the domain has been loaded previously.
    * @param problemfile The problem file.
    * @param fast if true it performs a fast parse, without reachability tests
    * or others.
    * @return true on success, error otherwise.
    **/
        bool parse_problem(const char * problemfile, bool fast=false);

    /**
    * Set or not fast parsing without performing any kind of test.
    **/
        inline void setFastMode(bool v=true) {fastMode = v;};

    /**
    * Returns whether or not we are in fast parsing mode
    **/
    inline bool isFastMode(void) {return fastMode;};

    /**
    * Returns the domain object loaded from a file.
    **/
    inline const Domain * getDomain(void) const {return domain;};

    /**
    * Returns the problem object loaded from a file.
    **/
    inline const Problem * getProblem(void) const {return problem;};

    Domain * domain;
    Problem * problem;
    TermTable * termtable;

    // Session the error stream belongs to (0 = no session)
    Engine * engine;
    void setEngine(Engine * e) {engine = e; wpython.setEngine(e);}
    // true if the PAPI owns the model and must free it in its destructor
    bool ownsModel;

    // structure to keep the files from which
    // we have read the information
    vector<string> files;
    // identifier of the currently open file
    // -1 means none
    int fileid;

    // class that contains the python interpreter
    PythonWrapper wpython;


    /**
    * Prints the SIADEX version used.
    */
    const char * ver(void) const;

    /** SIADEX version string (does not need a PAPI instance). */
    static const char * version(void);

    /**
    * Redirects the screen output to an internal stream
    */
    void resetOutStream(void);

    /**
    * Reads the last thing written to the internal output stream
    */
    const char * readOutStream(void);

    /**
    * Returns the temporal configuration in the current plan.
    */
    const char * getTFormat(void) const;

    time_t getTStart(void) const;

    TimeUnit getTUnit(void) const;

    /**
    * Sets temporal configuration parameters.
    **/
    void setFlagTUnit(TimeUnit tu);

    void setTFormat(string s);

    void setMTHorizon(int t);

    void setRTHorizon(int t);

    void setTStart(time_t t);

    /**
    * Registry of input adapters (HPDL bison, HDDL native). Loading
    * a domain/problem tries them in order instead of branching with
    * hddl::looksLike. See input/modelloader.hh.
    **/
    ModelLoaderRegistry * loaders;

    /** Records a file as the current origin (fileid = files.size()). */
    void recordFile(const std::string & name);

    /** Error stream of the session (cerr if the PAPI has no session). */
    ostream * errStream(void);

    /** HPDL parsing from the already read text (used by HpdlLoader). */
    Domain * parseDomainText(const std::string & text, const std::string & origin);
    Problem * parseProblemText(const std::string & text, const std::string & origin);
    /** Accessors used by the input adapters (see modelloader.cpp). */
    void setDomainCounters(int errors, int warnings) {n_domain_errors = errors; n_domain_warnings = warnings;}
    void setProblemCounters(int errors, int warnings) {n_problem_errors = errors; n_problem_warnings = warnings;}
    void markErrors(void) {errors = true;}
    void setHddlDomain(bool v) {hddlDomain = v;}
    hddl::DomainInfo & getHddlInfo(void) {return hddlInfo;}
    Domain * getModifiableDomain(void) {return domain;}
    void setDomain(Domain * d) {domain = d;}
    void setProblem(Problem * p) {problem = p;}

    // flag to indicate whether there was any kind of error during the parsing
    // of the pddl.
    bool errors;

    /**
    * Automatic translation HDDL -> HPDL (see input/hddl/hddl.hh). The files
    * HDDL are recognized by their structure, so it is not necessary to indicate the
    * format: a .hpdl or a .hddl can be passed indistinctly.
    * It is disabled with setHddlInput(false).
    */
    inline void setHddlInput(bool v=true) {hddlInput = v; if(loaders) loaders->setHddlEnabled(v);}

    /// true if the last domain read came in HDDL
    inline bool wasHddl(void) const {return hddlDomain;}

    /**
    * Returns the number of errors detected in the problem file
    **/
    inline int getNProblemErrors(void) const {return n_problem_errors;};

    /**
    * Returns the number of warnings detected in the problem file
    **/
    inline int getNProblemWarnings(void) const {return n_problem_warnings;};

    /**
    * Returns the number of errors detected in the domain file
    **/
    inline int getNDomainErrors(void) const {return n_domain_errors;};

    /**
    * Returns the number of warnings detected in the domain file
    **/
    inline int getNDomainWarnings(void) const {return n_domain_warnings;};

    protected:
        Domain *  loadDomain(const char * domainfile);
        Problem * loadProblem(const char * domainfile);
    Domain * loadDomain(istream * flow, const char * debugname);
    Problem * loadProblem(istream * flow, const char * debugname);
        bool fastMode;
    ostringstream * ostr;
    int n_problem_errors;
    int n_problem_warnings;
    int n_domain_errors;
    int n_domain_warnings;

    // HDDL translation (see input/hddl/hddl.hh)
    bool hddlInput;
    bool hddlDomain;
    hddl::DomainInfo hddlInfo;
};

#endif
