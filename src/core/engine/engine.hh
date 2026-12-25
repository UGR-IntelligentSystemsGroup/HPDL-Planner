#ifndef HPDL_ENGINE_ENGINE_HH
#define HPDL_ENGINE_ENGINE_HH

#include <string>
#include <sstream>
#include <iosfwd>

class Domain;
class Problem;
class TermTable;
class Plan;
class PAPI;

/**
 * Planner session.
 *
 * It is the owner of the state that used to live in module-global variables
 * (src/core/engine/engineDomain.cpp and company):
 *  - the loaded model: domain, problem and term table;
 *  - the error stream of the session;
 *  - the planner state (the Plan) and its identifier counter;
 *  - the domain read/write API, which used to be loose functions.
 *
 * loadDomain()/loadProblem()/parse() delegate to the parsing adapter
 * (PAPI) and adopt the model it creates. PAPI lends those pointers: the
 * Engine frees them.
 *
 * Every model object knows the session it belongs to (SessionObject).
 * The grammar and the core receive the Engine explicitly; there is no
 * global "active" session.
 */
class Engine {
    public:
        Engine(void);
        ~Engine(void);

        /** Loads the domain and/or the problem of the session. */
        bool loadDomain(const char * domainfile, bool fast = true);
        bool loadProblem(const char * problemfile, bool fast = true);
        bool parse(const char * domainfile, const char * problemfile, bool fast = true);

        Domain * getDomain(void) const;
        Problem * getProblem(void) const;
        TermTable * getTermTable(void) const;
        PAPI * getAPI(void) const { return api; }
        bool hasErrors(void) const;

        /** Error stream of this session. */
        std::ostream * err(void) const { return err_stream; }
        void setErrorStream(std::ostream * os);

        /** Plan of the session: creates it, keeps it and returns it. */
        Plan * createPlan(void);
        Plan * getPlan(void) const { return plan; }
        /** Plan the session is working on right now (0 if there is none). */
        Plan * getCurrentPlan(void) const { return current ? current : plan; }
        void setCurrentPlan(Plan * p) { current = p; }

        /** Identifier counter of the session. */
        int takeId(void) { return next_id++; }
        int currentId(void) const { return next_id; }
        void resetIds(void) { next_id = 0; }

        // --- Domain read/write API ----------------------------------------
        const char * printDomain(void);
        const char * getName(void);
        const char * getTypes(void);
        const char * getRootTypes(void);
        const char * getChildsOfType(int ParentId);
        const char * getConstants(void);
        const char * getTermName(int tid);
        bool isFunction(int pid);
        const char * getLiteralArgsList(int pid);
        const char * getLiteralName(int pid);
        const char * getPredicates(void);
        const char * getAxioms(void);
        const char * getAxiomName(int pid);
        const char * getAxiomArgsList(int pid);
        const char * getLiterals(void);
        const char * getFunctions(void);
        const char * getTaskName(int tid, int mid);
        bool existsTask(int tid, int mid);
        const char * getTasksNames(void);
        bool isCompoundTask(int id, int metaid);
        const char * getMethodName(int id, int metaid, int m_metaid);
        const char * getMethodsFromCompoundTask(int id, int metaid);
        const char * getPreconditionsFromTask(int id, int metaid);
        const char * getEffectsFromTask(int id, int metaid);
        const char * getTaskListFromMethod(int id, int metaid, int m_metaid);
        const char * getPreconditionsFromMethod(int id, int metaid, int m_metaid);
        const char * domainToPDDL(int ind);
        const char * domainWarnings();
        void setTaskName(int id, int metaid, const char * n);
        int getNumOfParameters(int id, int metaid);
        const char * getParameter(int id, int metaid, int index);

    private:
        Engine(const Engine &);
        Engine & operator=(const Engine &);

        void adopt(void);

        PAPI * api;
        Domain * domain;
        Problem * problem;
        TermTable * termtable;
        Plan * plan;
        Plan * current;
        std::ostream * err_stream;
        int next_id;

        // Buffers returned by the domain's textual getters.
        std::string scratch;
        std::ostringstream pddl_out;
};

#endif
