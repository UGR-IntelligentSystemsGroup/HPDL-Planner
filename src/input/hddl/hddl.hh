/**
 * @file hddl.hh
 * @brief Frontend HDDL: lee dominios y problemas HDDL (IPC) y los convierte en
 *        las estructuras internas del planificador (Domain / Problem).
 *
 * Capas del parser (ver README, seccion "Arquitectura de entrada"):
 *
 *   1. `sexp`         lee el texto parentizado y produce un arbol.
 *   2. `hddl` (aqui)  recorre el arbol y CONSTRUYE Domain/Problem llamando a la
 *                     misma API que usa la gramatica HPDL. No genera texto
 *                     intermedio ni vuelve a parsear nada.
 *   3. `hpdl` (bison) el otro frontend: escribe en las mismas estructuras.
 *   4. nucleo         Plan, agenda, causalidad, restricciones... solo ve
 *                     Domain/Problem, asi que no depende del lenguaje de entrada.
 *
 * Consecuencia: un dominio HDDL puede usar el tipado nativo del motor. No hacen
 * falta los predicados `type_member_*` que introduce pandaPIparser, que existen
 * solo porque el lenguaje HPDL no permite declarar el tipo de las variables
 * locales de un metodo.
 */

#ifndef HPDL_PARSER_HDDL_HH
#define HPDL_PARSER_HDDL_HH

#include <map>
#include <ostream>
#include <string>
#include <vector>

class Domain;
class Problem;

namespace hddl {

/// Lo que el frontend del dominio deja para el del problema.
struct DomainInfo {
    /// tipos para los que se ha declarado `type_member_<tipo>`
    std::vector<std::string> typeMembers;
    /// jerarquia de tipos (tipo -> supertipo inmediato)
    std::map<std::string, std::string> typeParents;
    /// constantes del dominio: (nombre, tipo)
    std::vector<std::pair<std::string, std::string> > constants;
    /// precondicion de cada accion serializada (id -> s-expresion), para poder
    /// compilar un :goal en el frente del problema
    std::vector<std::pair<int, std::string> > actionPreconditions;

    DomainInfo(void) {}
};

/// Acumula los mensajes del frontend y cuenta errores/avisos.
struct Diagnostics {
    std::ostream * out;
    std::string file;
    int errors;
    int warnings;

    explicit Diagnostics(std::ostream * o);

    void error(const std::string & msg);
    void warning(const std::string & msg);
};

/**
 * @brief Decide si un texto es HDDL y no HPDL.
 *
 * Mira la estructura, no la extension: `:hierarchy`/`:ordered-subtasks`/
 * `:method-preconditions` en los requisitos, metodos en la raiz del dominio,
 * `(:htn ...)` en el problema o `(:task ...)` sin metodos anidados.
 */
bool looksLike(const std::string & text);

/**
 * @brief Rellena `domain` a partir de un dominio HDDL.
 * @param text contenido del fichero
 * @param origin nombre del fichero (para los mensajes)
 * @param domain objeto ya creado por PAPI que se va a rellenar
 */
bool loadDomain(const std::string & text, const std::string & origin, Domain * domain,
                Diagnostics * diag, DomainInfo * info);

/**
 * @brief Rellena `problem` a partir de un problema HDDL.
 * El dominio tiene que estar cargado en el mismo PAPI.
 */
bool loadProblem(const std::string & text, const std::string & origin, Problem * problem,
                 Diagnostics * diag, const DomainInfo & info);

/**
 * @brief Lee un fichero completo. Devuelve false si no puede abrirlo.
 */
bool readWholeFile(const char * fileName, std::string * content);

} // namespace hddl

#endif
