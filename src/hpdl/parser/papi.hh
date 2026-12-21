/**
 * This class define de API for accessing the parser information from an
 * external program
 */

#ifndef PAPI_HH
#define PAPI_HH

#include "hpdl/common/constants.hh"
#include <iostream>
#include <fstream>
#include <assert.h>
#include <vector>
#include "hpdl/unify/unify.hh"
#include "hpdl/bindings/python/pythonWrapper.hh"
#include "hpdl/parser/hddl/hddl.hh"
#include "hpdl/parser/modelloader.hh"
class Domain;
class Problem;
class TermTable;
class Engine;

using namespace std;

ifstream * openfile(const char * fileName);
ofstream * openwfile(const char * fileName);

// Manejo de las unidades de tiempo
enum TimeUnit {TU_SECONDS=0, TU_MINUTES, TU_HOURS, TU_DAYS, TU_MONTHS, TU_YEARS, TU_UNDEFINED};

/**
 * Convierte una unidad temporal en un string.
 **/
string TimeUnit2String(const TimeUnit t);

/**
 * Estructura que almacena la api del planificador y del parser.
 * contiene metainformaci�n esencial para el proceso de planificaci�n
 * y el parseado.
 * Es una clase base a partir de la cual se puede extraer toda la informaci�n
 * necesaria.
**/
class PAPI {
    public:
    /**
    * El constructor de la clase.
    * Si se pasa una tabla de terminos, el PAPI la usa prestada y el modelo
    * (dominio, problema y tabla) pasa a ser propiedad de la sesion (Engine);
    * el PAPI no lo libera. Sin argumento crea su propia tabla y libera todo.
    **/
    explicit PAPI(TermTable * shared_termtable = 0);

    /**
    * El destructor.
    * Libera la memoria ocupada por el dominio y el problema y otras
    * estructuras de datos
    **/
        virtual ~PAPI(void);

    /**
    * Realiza el parseo del dominio y del problema.
    * @param domainfile El fichero de dominio.
    * @param problemfile El fichero de problema.
    * @param fast si es true hace un parseado r�pido, sin hacer test de alcanzabilidad
    * ni otros.
    * @return true si hubo �xito, error en otro caso.
    **/
        bool parse(const char * domainfile, const char * problemfile, bool fast=false);

    /**
    * Realiza el parseo del dominio y del problema.
    * @param domainfile El flujo de dominio.
    * @param problemfile El flujo de problema.
    * @param fast si es true hace un parseado r�pido, sin hacer test de alcanzabilidad
    * ni otros.
    * @return true si hubo �xito, error en otro caso.
    **/
        bool parse(istream * domainfile, istream * problemfile, bool fast=false);

    /**
    * Realiza el parseo del dominio.
    * @param domainfile El fichero de dominio.
    * @param fast si es true hace un parseado r�pido, sin hacer test de alcanzabilidad
    * ni otros.
    * @return true si hubo �xito, error en otro caso.
    **/
        bool parse_domain(const char * domainfile, bool fast=false);

    /**
    * Realiza el parseo del problema.
    * Es necesario que se haya cargado el dominio previamente.
    * @param problemfile El fichero de problema.
    * @param fast si es true hace un parseado r�pido, sin hacer test de alcanzabilidad
    * ni otros.
    * @return true si hubo �xito, error en otro caso.
    **/
        bool parse_problem(const char * problemfile, bool fast=false);

    /**
    * Establecer o no el parseado r�pido sin hacer ning�n tipo de test.
    **/
        inline void setFastMode(bool v=true) {fastMode = v;};

    /**
    * Devuelve si estamos o no en modo de parseado r�pido
    **/
    inline bool isFastMode(void) {return fastMode;};

    /**
    * Devuelve el objeto de dominio cargado a partir de un fichero.
    **/
    inline const Domain * getDomain(void) const {return domain;};

    /**
    * Devuelve el objeto de problema cargado a partir de un fichero.
    **/
    inline const Problem * getProblem(void) const {return problem;};

    Domain * domain;
    Problem * problem;
    TermTable * termtable;

    // Sesion a la que pertenece el flujo de errores (0 = sin sesion)
    Engine * engine;
    void setEngine(Engine * e) {engine = e; wpython.setEngine(e);}
    // true si el PAPI es dueno del modelo y debe liberarlo en su destructor
    bool ownsModel;

    // estructura para mantener los ficheros de los cuales
    // hemos leido la informaci�n
    vector<string> files;
    // identificador del fichero actualmente abierto
    // -1 indica ninguno
    int fileid;

    // clase que contiene el int�rprete de python
    PythonWrapper wpython;


    /**
    * Imprime la versi�n de SIADEX utilizada.
    */
    const char * ver(void) const;

    /** Cadena de version de SIADEX (no necesita instancia de PAPI). */
    static const char * version(void);

    /**
    * Redirige la salida a pantalla a un flujo interno
    */
    void resetOutStream(void);

    /**
    * Lee lo �ltimo escrito en el flujo de salida interno
    */
    const char * readOutStream(void);

    /**
    * Devuelve la configuraci�n temporal en el plan actual.
    */
    const char * getTFormat(void) const;

    time_t getTStart(void) const;

    TimeUnit getTUnit(void) const;

    /**
    * Establece par�metros de la configuraci�n temporal.
    **/
    void setFlagTUnit(TimeUnit tu);

    void setTFormat(string s);

    void setMTHorizon(int t);

    void setRTHorizon(int t);

    void setTStart(time_t t);

    /**
    * Registro de adaptadores de entrada (HPDL bison, HDDL nativo). La carga
    * de dominio/problema los prueba en orden en lugar de ramificar con
    * hddl::looksLike. Ver hpdl/parser/modelloader.hh.
    **/
    ModelLoaderRegistry * loaders;

    /** Anota un fichero como origen actual (fileid = files.size()). */
    void recordFile(const std::string & name);

    /** Flujo de errores de la sesion (cerr si el PAPI no tiene sesion). */
    ostream * errStream(void);

    /** Parseo HPDL a partir del texto ya leido (lo usa HpdlLoader). */
    Domain * parseDomainText(const std::string & text, const std::string & origin);
    Problem * parseProblemText(const std::string & text, const std::string & origin);
    /** Accesores que usan los adaptadores de entrada (ver modelloader.cpp). */
    void setDomainCounters(int errors, int warnings) {n_domain_errors = errors; n_domain_warnings = warnings;}
    void setProblemCounters(int errors, int warnings) {n_problem_errors = errors; n_problem_warnings = warnings;}
    void markErrors(void) {errors = true;}
    void setHddlDomain(bool v) {hddlDomain = v;}
    hddl::DomainInfo & getHddlInfo(void) {return hddlInfo;}
    Domain * getModifiableDomain(void) {return domain;}
    void setDomain(Domain * d) {domain = d;}
    void setProblem(Problem * p) {problem = p;}

    // flag para indicar si hubo alg�n tipo de error durante el parseado
    // del pddl.
    bool errors;

    /**
    * Traduccion automatica HDDL -> HPDL (ver hpdl/parser/hddl/hddl.hh). Los ficheros
    * HDDL se reconocen por su estructura, asi que no hace falta indicar el
    * formato: se puede pasar indistintamente un .hpdl o un .hddl.
    * Se desactiva con setHddlInput(false).
    */
    inline void setHddlInput(bool v=true) {hddlInput = v; if(loaders) loaders->setHddlEnabled(v);}

    /// true si el ultimo dominio leido venia en HDDL
    inline bool wasHddl(void) const {return hddlDomain;}

    /**
    * Devuelve el n�mero de errores detectados en el fichero de problema
    **/
    inline int getNProblemErrors(void) const {return n_problem_errors;};

    /**
    * Devuelve el n�mero de warnings detectados en el fichero de problema
    **/
    inline int getNProblemWarnings(void) const {return n_problem_warnings;};

    /**
    * Devuelve el n�mero de errores detectados en el fichero de dominio
    **/
    inline int getNDomainErrors(void) const {return n_domain_errors;};

    /**
    * Devuelve el n�mero de warnings detectados en el fichero de dominio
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

    // traduccion HDDL (ver hpdl/parser/hddl/hddl.hh)
    bool hddlInput;
    bool hddlDomain;
    hddl::DomainInfo hddlInfo;
};

#endif
