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
 * It is the owner of the state that used to live in module-global variables:
 *  - the loaded model: domain, problem and term table;
 *  - the error stream of the session;
 *  - the planner state (the Plan) and its identifier counter;
 *
 * parse() delegates to the parsing adapter (PAPI) and adopts the model
 * it creates. PAPI lends those pointers: the Engine frees them.
 *
 * Every model object knows the session it belongs to (SessionObject).
 * The grammar and the core receive the Engine explicitly; there is no
 * global "active" session.
 */
class Engine {
    public:
        Engine(void);
        ~Engine(void);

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
        /** Plan the session is working on right now (0 if there is none). */
        Plan * getCurrentPlan(void) const { return current ? current : plan; }
        void setCurrentPlan(Plan * p) { current = p; }

        /** Identifier counter of the session. */
        int takeId(void) { return next_id++; }
        int currentId(void) const { return next_id; }
        void resetIds(void) { next_id = 0; }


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
};

#endif
