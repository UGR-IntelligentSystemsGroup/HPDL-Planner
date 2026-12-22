# HPDL-Planner

Planificador/optimizador **HTN** (Hierarchical Task Network) con tareas compuestas de
orden parcial, planificacion temporal y numerica. El lenguaje de entrada es **HPDL**,
pero tambien lee **HDDL** (el de las competiciones IPC) directamente, sin traduccion
previa: ver [HDDL](#hddl).

Articulo de referencia: <https://www.aaai.org/Papers/ICAPS/2006/ICAPS06-007.pdf>

---

## Compilar y ejecutar

**Requisitos** (los unicos): `cmake` >= 3.16 y un compilador de C++ (`g++` o `clang++`).

```bash
sudo apt-get install -y cmake g++
```

> No hacen falta `flex`, `bison` ni `libfl-dev`: el parser y el escaner se entregan ya
> generados en `src/input/grammar/generated/`, y el `FlexLexer.h` que necesitan esta
> en `third_party/flex/`.
> Solo los necesitas si modificas la gramatica (ver *Regenerar la gramatica*).

### Linux / WSL

```bash
./build.sh                                                                  # -> build/planner
./build/planner -d examples/blocks.hpdl -p examples/blocks-problem.hpdl
```

O con `make`:

```bash
make                 # compila -> build/planner
make example         # compila y resuelve el ejemplo minimo
make run ARGS="-d mi_dominio.hpdl -p mi_problema.hpdl"
make distclean       # borra build/
```

### Windows

El codigo usa APIs POSIX (`getopt.h`, `pthread.h`), asi que se compila dentro de **WSL**
(recomendado) o de cualquier Linux/contenedor:

```powershell
wsl -e bash -lc "cd /mnt/c/ruta/al/HPDL-Planner && ./build.sh"
wsl -e bash -lc "cd /mnt/c/ruta/al/HPDL-Planner && ./build/planner -d examples/blocks.hpdl -p examples/blocks-problem.hpdl"
```

---

## Uso

```
planner [opciones] --domain_file (-d) <dominio.hpdl> --problem_file (-p) <problema.hpdl>
planner --help
```

| Opcion | Efecto |
|---|---|
| `-v[1-3]` | nivel de detalle por pantalla |
| `-t` | imprime el arbol de descomposicion del plan |
| `-g` | depurador integrado |
| `-o <fichero>` | escribe el plan en texto plano |
| `-x <fichero>` | escribe el plan en XML (plan y red temporal si el dominio es temporal) |
| `-j <fichero>` | escribe el plan en JSON (acciones y estadisticas) |
| `--time_limit <s>` / `--depth_limit <n>` / `--expansions_limit <n>` | limites |
| `-s <n>` / `--seed <n>` | semilla aleatoria |
| `--search <nombre>` | estrategia de busqueda (`dfs` por defecto; `--search list` lista las disponibles) |

En los dominios **HPDL** el problema expresa su objetivo como red de tareas HTN
(`(:tasks-goal ...)`); en los dominios **HDDL** el `(:goal ...)` PDDL se compila a una red
de tareas (ver [HDDL](#hddl)):

```
(:tasks-goal
   :tasks (make-on a b))
```

`tools/format_output.py` convierte la salida de `-t` al arbol de descomposicion en el
formato del validador de pandaPIparser:

```bash
# el arbol de -t va por stderr: hay que unir los dos flujos con 2>&1
./build/planner -t -d examples/blocks.hpdl -p examples/blocks-problem.hpdl > plan.txt 2>&1
python3 tools/format_output.py plan.txt
```

`-t` imprime el arbol tanto con dominios HPDL como HDDL (el arbol va por stderr y las
lineas `:action` del plan por stdout).

Los dominios/problemas de ejemplo estan en `examples/` (ver `examples/README.md`).

---

## HDDL

El planificador reconoce el formato HDDL por la estructura del fichero, asi que
basta pasarle el dominio y el problema tal como vienen de la competicion (o de
`unified_planning`): no hace falta `pandaPIparser` ni ninguna bandera.

```bash
./build/planner -d domain.hddl -p instance.1.pb.hddl -o plan.txt
```

### Arquitectura de entrada

La entrada esta separada en capas; el **nucleo de planificacion** (`core/planner/`,
`core/constraints/`, `core/unify/`, `core/undo/`) solo conoce `Domain` y `Problem` y no
cambia al anadir un lenguaje:

```
        texto                         IR (estructuras internas)      nucleo
  ─────────────────────           ─────────────────────────────   ─────────────
  HPDL ──[input/grammar/parser.yy]──┐
                                     ├──▶ Domain + Problem ────────▶  Plan, agenda,
  HDDL ──[sexp]──[hddl]──────────────┘       (tipos, tareas,          causalidad,
          lexer    builder              metodos, red inicial)         restricciones
```

- `input/hddl/sexp.{hh,cpp}`: lector generico de expresiones S (solo construye el arbol).
- `input/hddl/hddl.{hh,cpp}`: frontend HDDL. **Construye `Domain`/`Problem` llamando a
  la misma API que la gramatica HPDL** (`Domain::addTask/addLiteral/addType`,
  `CompoundTask`, `Method`, `TaskNetwork`, `TermTable`...). No genera texto
  intermedio ni vuelve a parsear nada.
- `input/grammar/parser.yy` + `input/grammar/lexer.ll`: frontend HPDL (bison/flex),
  escribe en las mismas estructuras.
- **Puerto `ModelLoader`** (`input/modelloader.hh`): cada lenguaje es un adaptador con
  `accepts(texto)` y `loadDomain`/`loadProblem`. `ModelLoaderRegistry::select` recorre
  el registro en orden y elige el primero que acepta el texto. Adaptadores:
  `HddlLoader` (`accepts` usa `hddl::looksLike`) y `HpdlLoader` (la gramatica
  bison/flex, que acepta siempre como caso por defecto). `PAPI::loadDomain/loadProblem`
  (`input/papi.cpp`) lee el fichero y delega en el registro; ya no decide el frontend
  por su cuenta.

Anadir un tercer lenguaje (por ejemplo un JSON de un LLM) seria otro frontend que
rellene `Domain`/`Problem`; nada del nucleo cambia.

### Equivalencias y decisiones

| HDDL | Estructura interna |
|---|---|
| `(:task t :parameters (...))` + `(:method ...)` en la raiz | `CompoundTask` + sus `Method` |
| `:task (t ?a ?b)` de un metodo | los argumentos se mapean a los parametros de la tarea |
| `:ordered-subtasks` | red secuencial (`TaskNetwork::link` en cadena) |
| `:subtasks` + `:ordering` | red de orden parcial (`link` por cada `<`) |
| `:subtasks` sin orden | red en paralelo |
| `(:htn :tasks ...)` en el problema | red de tareas objetivo |
| `(:goal (and ...))` en el problema | red de tareas compilada (ver abajo) |
| tipado de objetos | tipos reales del motor, sin aplanar |
| metodo sin subtareas (`:ordered-subtasks (and)`) | accion vacia `noop-empty` (inline) |

Dos cosas que **no** son traduccion de sintaxis sino necesidades del motor:

- **Guardas de tipo.** `Plan` no renombra las variables locales de un metodo al
  expandirlo: solo quedan ligadas las que aparecen en un literal **positivo** de su
  precondicion. Para las demas se sintetiza `(type_member_<tipo> ?v)` en la
  precondicion y sus hechos en `:init` (lo mismo que hace `pandaPIparser`, y por el
  mismo motivo). Las guardas van primero, que es el orden con el que el motor
  aprovecha la restriccion de tipos.
- **`same`.** HPDL no expresa igualdad entre objetos, asi que `(= ?a ?b)` se
  convierte en `(same ?a ?b)` con `(same x x)` en `:init`.

Se ignoran con aviso: `:constraints` (HPDL no las expresa).

### `:goal` PDDL

Si el problema trae `(:goal ...)` en vez de `(:htn ...)`, el frontend lo **compila a
una red de tareas** por regresion, que es lo unico que el motor sabe planificar:

- por cada literal del objetivo se crea `__goal_<k>_<predicado>`;
- cada tarea tiene un metodo `already` (su precondicion es el propio literal, red
  vacia) y un metodo por cada accion que produce ese literal;
- el metodo de una accion exige como **subtareas** sus precondiciones positivas
  (que se compilan igual, recursivamente) y despues la accion;
- las precondiciones negativas no se pueden "lograr": quedan como condicion.

Un `chain` de literales en curso corta los ciclos y la recursion se acota a 6
niveles (lo que no se puede compilar se deja como condicion normal). Solo se
compilan **conjunciones de literales positivos con argumentos constantes**: `not`,
`or`, `forall`, `exists` e `imply` se omiten con aviso.

La compilacion necesita las precondiciones de las acciones, asi que **solo esta
disponible con dominios leidos en HDDL**; con un dominio HPDL se emite un error
explicando que ahi el objetivo se escribe con `(:tasks-goal ...)`.

```bash
# dominio y problema en PDDL/HDDL clasico: solo :goal, sin :htn
./build/planner -d blocks.hddl -p problema.hddl -o plan.txt
```

### Estado con los benchmarks IPC de `unified_planning`

28 instancias HDDL pasadas tal cual (tope 30 s): **18 resueltas** (17 con acciones y
`2020-to-Robot`, cuyo plan es vacio: su HTN ya no requiere nada) y 10 sin plan. La
misma bateria traducida a HPDL con el script de apoyo da el mismo veredicto.

Los que quedan sin plan no fallan por lectura: en los casos revisados (Snake,
Factories-simple, Woodworking) la traza del frontend nativo coincide con la del
`.hpdl` equivalente. El problema es de busqueda: en `2020-to-Factories-simple` la
recursion (`m_get_resource` -> `construct_factory` -> `m_get_resource`) agota la
pila; en los `*-Learned` y `GTOHP` el objetivo real esta en el `:goal` plano, que
esos problemas acompanan de un `:htn` (y entonces manda el `:htn`).

El orden de las guardas influye en la busqueda (es un heuristico, no semantica):
con las guardas al final Childsnack y Entertainment no encuentran plan; con ellas
al principio, Snake lo pierde. Se deja al principio, como pandaPIparser.

Para desactivar el frontend HDDL esta `PAPI::setHddlInput(false)`; desde la linea
de ordenes no hay opcion porque la deteccion es automatica. Los avisos salen por
stderr con el prefijo `(hddl)`.

---

## Estructura del codigo

```
src/main.cpp                 main (punto de entrada de la CLI)
src/core/                    el hexagono: lo que el motor necesita, sin saber de ficheros
src/input/                   puerto de entrada + adaptadores (frontends HPDL y HDDL)
src/output/                  puerto de salida + adaptadores (texto, XML, JSON)
src/bindings/python/         interprete Python 3 embebido (opcional, autodetectado)
third_party/flex/            FlexLexer.h (evita depender del paquete libfl-dev)
examples/                    dominios y problemas de ejemplo
tests/fixtures/{hpdl,hddl}/  fixtures por lenguaje (ipc2020-transport/ aparte)
tools/                       utilidades (format_output.py, regenerate_parser.sh)
build/                       generado por CMake (ignorado por git)
```

El arbol se organiza por **papel arquitectonico** y no por tipo de fichero: las
cabeceras viven junto a su implementacion (`.hh` + `.cpp` en la misma carpeta).

| Paquete (`src/`) | Papel | Contenido |
|---|---|---|
| `core/common/` | nucleo | base: terminos, tipos, tabla de terminos, simbolos, meta, constantes |
| `core/lang/` | nucleo | lenguaje de dominio: literales, fluentes, funciones, axiomas, `textTag` |
| `core/lang/goals/` | nucleo | tipos de objetivo (`and`, `or`, `forall`, `exists`, `imply`, `sort`, ...) |
| `core/lang/effects/` | nucleo | tipos de efecto (`and`, `forall`, `when`, fluentes, temporales) |
| `core/htn/` | nucleo | tareas, metodos y redes de tareas |
| `core/domain/` | nucleo | dominio y problema |
| `core/planner/` | nucleo | motor: plan, agenda (`stacknode`), causalidad, reglas de control |
| `core/planner/search/` | nucleo (puertos) | estrategia de busqueda (`SearchStrategy` + `DepthFirstSearch`), lista abierta (`Frontier`: `LifoFrontier`, `FifoFrontier`), heuristica (`Heuristic` + `ZeroHeuristic`) y `SearchConfig` |
| `core/constraints/` | nucleo | red de restricciones temporales (TCNM/AC3) |
| `core/unify/` | nucleo | unificacion de terminos |
| `core/undo/` | nucleo | deshacer cambios de estado |
| `core/engine/` | nucleo | sesion (`Engine`), estado activo de la planificacion |
| `core/debug/` | nucleo | depurador integrado |
| `core/legacy/` | nucleo (muerto) | codigo que no se compila (excluido en `CMakeLists.txt`: `constraints/tcnm-pc2*`, `planner/replan`, `planner/oldDecision`) |
| `input/` | puerto + adaptadores | `papi` y `modelloader`: la fachada de carga y su registro de frontends |
| `input/grammar/` | adaptador HPDL | gramatica bison/flex (`parser.yy`, `lexer.ll`) y `generated/` |
| `input/hpdl/` | adaptador HPDL | lexer de HPDL (`MyLexer`) |
| `input/hddl/` | adaptador HDDL | frontend HDDL nativo (`sexp` + `hddl`) |
| `output/` | puerto + adaptadores | `PlanWriter` (texto, XML, JSON), `xmlwriter` |

### Estrategia de busqueda

El algoritmo de busqueda es un puerto (`core/planner/search/searchstrategy.hh`):

- **`SearchStrategy`** (`searchstrategy.hh`): `search(Plan *)` corre la busqueda
  completa sobre un plan ya inicializado. El registro `SearchStrategies` lo
  resuelve por nombre (`create`, `names`). Adaptador por defecto:
  **`DepthFirstSearch`** (`dfssearch.hh/.cpp`), la DFS historica de SIADEX
  (el antiguo `Plan::mainLoop`), byte a byte igual que antes del puerto.
- **`Frontier`** (`frontier.hh`): contrato de lista abierta con los adaptadores
  `LifoFrontier` (por defecto, orden DFS) y `FifoFrontier` (orden BFS), y su
  registro `Frontiers`. La DFS actual sigue usando `Plan::stack` como lista
  abierta: es tambien la cadena de contextos que leen `getContext()` /
  `getCurrentAgenda()`, asi que el puerto queda listo para las estrategias que
  lo necesiten sin tocar el comportamiento por defecto.
- **`Heuristic`** (`heuristic.hh`): evaluacion de un contexto (`evaluate`, 0 =
  sin guia) para futuros best-first / IDA*. Adaptador por defecto:
  **`ZeroHeuristic`**.
- **`SearchConfig`** (`searchconfig.hh`): nombre de estrategia, lista abierta y
  heuristica, mas los limites y flags de siempre. `Plan::configureSearch(cfg)`
  resuelve los nombres contra los registros, inyecta los objetos y copia los
  limites. `Plan` es dueno de los objetos inyectados (los libera en su
  destructor o al sustituirlos); `setSearchStrategy` / `setFrontier` /
  `setHeuristic` aceptan 0 para liberarlos.

Para anadir un algoritmo nuevo basta con implementar `SearchStrategy`,
registrarlo en `SearchStrategies` (y su nombre en `names()`) y usar los puertos
`Frontier` / `Heuristic` si los necesita. `--search <nombre>` elige la
estrategia en la linea de ordenes; `--search list` las lista y un nombre
desconocido se rechaza con la lista de disponibles (codigo de salida 1, sin
plan). El adaptador DFS accede a los internos de `Plan` que necesita el bucle
(`stack`, `stack_copy`, `tasknetwork`, `domain`, `stp`, `nodeCounter`,
`TSTART` y `solve(StackNode *)`) solo a traves de `PlanSearchAccess`
(`planaccess.hh`), que es el unico `friend` de `Plan`.

Los `#include` son **cualificados por rol** (`#include "core/planner/plan.hh"`,
`#include "input/papi.hh"`, `#include "output/planwriter.hh"`) en vez de por nombre
suelto, asi que basta con anadir `src/` al *include path*.

---

## Tests

Bateria de tests de integracion (40 tests, sin dependencias externas), pensada para
detectar regresiones en el build, el parser, la planificacion y la estructura del repo:

```bash
./build.sh && ctest --test-dir build --output-on-failure   # con CTest
make check                                                 # compila y ejecuta todo
tests/run_tests.sh build/planner                           # sin cmake
```

Detalle de lo que cubre (y de sus limitaciones conocidas) en `tests/README.md`.

---

## Limitaciones conocidas

- **Codigo de salida 0 aunque haya errores de parseo** (o el fichero de dominio no
  exista): el `main` termina con `EXIT_SUCCESS` y, si el parseo fallo, no hay plan. Hay
  que mirar los mensajes de error o el fichero de plan, no el codigo de retorno.
- **La comprobacion de integridad `check_key()` caduca el 2029-12-31 23:00 UTC**: desde
  esa fecha el planificador sale con codigo 0 sin planificar (ver *Notas de
  mantenimiento*).

---

## Regenerar la gramatica

`src/input/grammar/generated/` se versiona para que compilar no requiera `flex` ni
`bison`. Para que no se compilen parsers desincronizados, el build compara la huella de
`input/grammar/parser.yy` y `input/grammar/lexer.ll` con `grammar/generated/grammar.sha256`
y aborta si no coinciden.

Tras modificar la gramatica:

```bash
sudo apt-get install -y flex bison
tools/regenerate_parser.sh
```

---

## Notas de mantenimiento

- **Compilar no requiere dependencias extra**: cmake + compilador, y nada mas.
- **Interprete Python embebido (opcional, autodetectado).** Lo necesita
  `examples/bloques.hpdl` (su funcion `(igual ?x ?y)`). Si estan las cabeceras de
  Python 3 se compila; si no, se desactiva sin romper el build. Se controla con
  `-DHPDL_PYTHON=AUTO|ON|OFF` (por defecto `AUTO`):

  ```bash
  sudo apt-get install python3-dev          # habilita el soporte
  cmake -S . -B build -DHPDL_PYTHON=ON      # o forzarlo / desactivarlo con OFF
  ```
- El interprete embebido se porto de **Python 2.7 (EOL) a Python 3**.
- **Sin readline**: se elimino el codigo, que ademas estaba muerto (habia un lector de
  linea propio que ya se usaba).
- Estandar **C++14**, probado con `g++ 13`, Bison 3.8 y Flex 2.6.
  (C++17 rompe por ambiguedad de `std::data` en `src/core/common/check.cpp`.)
- **`check_key()` (`src/core/common/check.cpp`)**: comprobacion de integridad del
  binario (CRC de una cadena embebida) con caducidad fijada en **2029-12-31 23:00 UTC**.
  Se llama en `main.cpp` justo antes de `solve()`: si el CRC no cuadra o la fecha ya
  paso, termina con `exit(0)` sin plan y sin mensaje. Viene del codigo original y se
  mantiene tal cual; no hay opcion para desactivarla.
- Build *out-of-source*: no deja `parser.cpp` / `lexer.cpp` dentro del arbol de fuentes.

---

## Cita

```bibtex
@inproceedings{fdez2006bringing,
  title={Bringing users and planning technology together. Experiences in SIADEX},
  author={Fdez-Olivares, Juan and Castillo, Luis and Garc{\i}a-P{\'e}rez, Oscar and Palao, Francisco},
  year={2006}
}
```
