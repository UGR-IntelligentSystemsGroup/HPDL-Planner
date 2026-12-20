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
 * Sesion del planificador.
 *
 * Es la duena del estado que antes vivia en variables globales de modulo
 * (src/parser/interface.cpp y compania):
 *  - el modelo cargado: dominio, problema y tabla de terminos;
 *  - el flujo de errores de la sesion;
 *  - el estado del planificador (el Plan) y su contador de identificadores;
 *  - la API de lectura/escritura del dominio que antes eran funciones sueltas
 *    de interface.cpp sobre domain_interface / termtable.
 *
 * loadDomain()/loadProblem()/parse() delegan en el adaptador de parsing
 * (PAPI) y adoptan el modelo que este crea. PAPI presta esos punteros: los
 * libera el Engine.
 *
 * El nucleo que aun no recibe el Engine por parametro (gramatica bison,
 * plan.cpp, depurador) lo alcanza con Engine::active(), la sesion sobre la que
 * estan trabajando; ver hpdl/engine/bridge.hh.
 */
class Engine {
    public:
        Engine(void);
        ~Engine(void);

        /** Carga el dominio y/o el problema de la sesion. */
        bool loadDomain(const char * domainfile, bool fast = true);
        bool loadProblem(const char * problemfile, bool fast = true);
        bool parse(const char * domainfile, const char * problemfile, bool fast = true);

        Domain * getDomain(void) const { return domain; }
        Problem * getProblem(void) const { return problem; }
        TermTable * getTermTable(void) const { return termtable; }
        PAPI * getAPI(void) const { return api; }
        bool hasErrors(void) const;

        /** Flujo de errores de esta sesion. */
        std::ostream * err(void) const { return err_stream; }
        void setErrorStream(std::ostream * os);

        /** Plan de la sesion: lo crea, lo guarda y lo devuelve. */
        Plan * createPlan(void);
        Plan * getPlan(void) const { return plan; }
        /** Plan sobre el que trabaja la sesion ahora mismo (0 si no hay). */
        Plan * getCurrentPlan(void) const { return current ? current : plan; }
        void setCurrentPlan(Plan * p) { current = p; }

        /** Contador de identificadores de la sesion. */
        int takeId(void) { return idCounter++; }
        void resetIds(void) { idCounter = 0; }

        /** Marca esta sesion como la activa (la usan los accesos heredados). */
        void activate(void);

        /** Sesion activa, o 0 si no hay ninguna. */
        static Engine * active(void) { return active_engine; }

        static PAPI * apiOfActive(void);
        static std::ostream * errStreamOfActive(void);
        static int & idOfActive(void);
        static Plan * planOfActive(void);

        // --- API de lectura/escritura del dominio ----------------------------
        char * printDomain(void);
        char * getName(void);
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
        char * getMethodName(int id, int metaid, int m_metaid);
        char * getMethodsFromCompoundTask(int id, int metaid);
        char * getPreconditionsFromTask(int id, int metaid);
        char * getEffectsFromTask(int id, int metaid);
        char * getTaskListFromMethod(int id, int metaid, int m_metaid);
        char * getPreconditionsFromMethod(int id, int metaid, int m_metaid);
        char * domainToPDDL(int ind);
        char * domainWarnings();
        void setTaskName(int id, int metaid, const char * n);
        int getNumOfParameters(int id, int metaid);
        char * getParameter(int id, int metaid, int index);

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
        int idCounter;
        Engine * prev_active;

        // Buffers devueltos por los getters textuales del dominio.
        std::string scratch;
        std::ostringstream pddl_out;

        static Engine * active_engine;
};

#endif
