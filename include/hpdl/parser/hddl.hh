/**
 * @file hddl.hh
 * @brief Lectura de dominios y problemas en HDDL (HTN Planning Definition
 *        Language, el usado en las competiciones IPC 2020).
 *
 * SIADEX parsea HPDL. Este modulo traduce un fichero HDDL al dialecto HPDL
 * equivalente en memoria, de forma que el planificador acepta indistintamente
 * `.hpdl` y `.hddl` sin necesitar pandaPIparser ni ningun paso previo.
 *
 * Correspondencia HDDL -> HPDL (la misma que produce `pandaPIparser -H`, para
 * que los dominios ya traducidos y los leidos directamente se comporten igual):
 *
 *  - `(:task t :parameters (?x - s))` sin metodos  -> `(:task t :parameters (?x - s))`
 *  - `(:method m ... :task (t ...))` en la raiz    -> metodo dentro de su tarea
 *  - `:subtasks` + `:ordering`                     -> red parcial `( ... )` por niveles
 *  - `:ordered-subtasks`                           -> red secuencial `( a b c )`
 *  - `:subtasks` sin orden                         -> red en paralelo `[ a b c ]`
 *  - problema `(:htn ...)`                         -> `(:tasks-goal :tasks ...)`
 *  - tipado                                        -> predicados `(type_member_<tipo> ?v - object)`
 *                                                     mas los hechos correspondientes en `:init`
 *  - `(= ?a ?b)` sobre objetos                     -> `(same ?a ?b)` con `(same x x)` en `:init`
 *  - `:goal` PDDL plano                            -> se ignora con aviso (SIADEX no lo soporta)
 *  - `:constraints` de metodos/HTN                 -> se ignoran con aviso
 */

#ifndef HPDL_PARSER_HDDL_HH
#define HPDL_PARSER_HDDL_HH

#include <map>
#include <string>
#include <vector>

namespace hddl {

/**
 * Informacion del dominio necesaria para traducir despues el problema
 * (jerarquia de tipos, constantes y si se ha usado `same`).
 */
struct DomainMeta {
    /// nombre del dominio (se reutiliza en el problema: el parser comprueba que coincidan)
    std::string name;
    /// tipo -> supertipo inmediato (`object` si no tiene)
    std::map<std::string, std::string> parents;
    /// tipos en orden de declaracion (incluidos los implicados)
    std::vector<std::string> types;
    /// constantes del dominio: (nombre, tipo)
    std::vector<std::pair<std::string, std::string> > constants;
    /// true si algun sitio usa igualdad entre objetos
    bool usesSame;

    DomainMeta(void) : usesSame(false) {}
};

/**
 * @brief Devuelve true si el texto parece un fichero HDDL y no HPDL.
 *
 * Se apoya en construcciones que solo existen en HDDL: `:hierarchy`,
 * `:ordered-subtasks`, `:ordered-tasks`, `:subtasks`, una seccion `(:htn` en el
 * problema o la declaracion `(:task ...)` sin bloque de metodos anidado.
 */
bool looksLikeHddl(const std::string & text);

/**
 * @brief Convierte un dominio HDDL a HPDL.
 * @param text contenido del fichero HDDL
 * @param outDomain texto HPDL resultante
 * @param meta informacion que hara falta para el problema
 * @param warnings avisos sobre construcciones omitidas
 * @param error descripcion del fallo si devuelve false
 */
bool convertDomain(const std::string & text, std::string * outDomain,
                   DomainMeta * meta, std::vector<std::string> * warnings,
                   std::string * error);

/**
 * @brief Convierte un problema HDDL a HPDL.
 * @param text contenido del fichero HDDL
 * @param meta informacion devuelta por convertDomain
 * @param outProblem texto HPDL resultante
 */
bool convertProblem(const std::string & text, const DomainMeta & meta,
                    std::string * outProblem, std::vector<std::string> * warnings,
                    std::string * error);

/**
 * @brief Lee un fichero completo. Devuelve false si no puede abrirlo.
 */
bool readWholeFile(const char * fileName, std::string * content);

} // namespace hddl

#endif
