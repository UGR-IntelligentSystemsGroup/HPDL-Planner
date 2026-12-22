# Batería de tests

Verifica que los cambios del proyecto (build modernizado, reorganización en
subsistemas, eliminación de dependencias, port a Python 3) no han alterado el
comportamiento del planificador.

## Cómo se ejecuta

```bash
# con CTest (42 tests, granulares)
./build.sh && ctest --test-dir build --output-on-failure

# o compilar y ejecutar de una vez
make check

# o directamente, sin cmake
tests/run_tests.sh build/planner            # toda la batería
tests/run_tests.sh build/planner plan_blocks  # un test concreto
```

`run_tests.sh` sale con 0 si todo pasa, 1 si algo falla y 77 si el test no se
puede ejecutar en este entorno (CTest lo marca como *skipped* en vez de como
fallo).

## Qué cubre

| Grupo | Tests | Protege contra |
|---|---|---|
| Arranque y CLI | `binario_existe`, `ayuda`, `sin_argumentos` | que el binario no arranque o cambie la interfaz de línea de órdenes |
| Parser | `parse_blocks`, `parse_move`, `parse_hddl` | que un dominio válido deje de parsear |
| Planificación (golden) | `plan_blocks`, `plan_move`, `plan_hddl`, `plan_hddl_const`, `plan_goal_hddl`, `plan_bloques`, `determinismo` | que el motor devuelva **otro plan** sin querer (`determinismo` usa `-s 7` y exige además que la opción no se rechace y que el plan no esté vacío) |
| Recursión y ciclos | `plan_iteracion`, `ciclo_sin_avance` | que la poda de ciclos mate la recursión legítima (tarea que se repite con progreso) o que deje de cortar un bucle que no avanza |
| Entradas inválidas | `rechaza_goal_plano`, `rechaza_sintaxis`, `rechaza_dominio_incorrecto` | que se acepten dominios/problemas mal formados o que se genere un plan con ellos |
| Estrategia de busqueda | `search_dfs_por_defecto`, `search_desconocida` | que `--search dfs` siga siendo el mismo algoritmo que el defecto y que un nombre desconocido se rechace listando las disponibles sin generar plan |
| Formatos de salida | `salida_texto` (`-o`), `salida_xml` (`-x`), `salida_xml_temporal` (`-x` con dominio temporal), `salida_json` (`-j`), `arbol` (`-t`), `arbol_hddl` (`-t` con HDDL), `format_output`, `format_output_repeat`, `format_output_order`, `panda_valida` | que se rompa la salida en texto, XML o JSON o el árbol de descomposición; `salida_xml` exige el documento completo (`</plan>` y acciones) y `rc=0`; `arbol_hddl` cubre que `-t` imprima el árbol también con dominios HDDL; `panda_valida` valida con `pandaPIparser` los planes formateados (se omite si no está) |
| Python embebido | `plan_bloques` | que el intérprete embebido deje de funcionar (se omite si se compiló sin `python3-dev`) |
| Invariantes del repo | `includes_resueltos`, `gramatica_sincronizada`, `sin_python2`, `layout`, `sin_flex_bison_en_cmake`, `parser_reproducible`, `sin_bridge`, `sin_arbol_viejo`, `sin_hpdl_anidado`, `estandar_cpp23`, `sin_idioms_cpp98` | regresiones del refactor: includes huérfanos, `grammar/generated/` desincronizado, vuelta a la API de Python 2, pérdida de la división por papel (`src/core`, `src/input`, `src/output`, `src/bindings/python`), vuelta a exigir flex/bison, vuelta del puente de sesión activa (`bridge.hh`), vuelta de los árboles viejos (`include/`, `yacc/`, `generated/`, `src/hpdl/`), del prefijo de paquete `hpdl/`, vuelta a un estándar anterior a C++23 o de idiomas C++98 obsoletos (`bind1st`, `bind2nd`, `mem_fun`, `unary_function`, `random_shuffle`, `auto_ptr`, `ptr_fun`) |

Los tests de planificación se comparan contra ficheros *golden* en
`tests/expected/`, generados a partir de ejecuciones verificadas a mano. Si un
cambio altera un plan de forma deliberada, hay que actualizar el golden.

## Añadir un test

1. Añade el fixture en `tests/fixtures/hpdl/` o `tests/fixtures/hddl/` según su lenguaje.
2. Escribe la función `t_mi_test()` en `tests/run_tests.sh` (usa los ayudantes
   `ok`, `no`, `skip`, `eq`, `has`, `lack`).
3. Añade el nombre a la lista `TESTS` del script y a `HPDL_TESTS` en
   `CMakeLists.txt`.

## Limitaciones conocidas

- **`:goal` plano con dominio HPDL.** El frontend HDDL compila el `:goal` a una red
  de tareas, pero necesita las precondiciones de las acciones, que solo conoce si el
  dominio se ha leído en HDDL. Con un dominio HPDL se emite un error explicando que
  ahí el objetivo se escribe con `(:tasks-goal ...)` (antes el parser moría con
  segfault). El test `rechaza_goal_plano` cubre ese caso.
- **El código de salida del planificador es 0 aunque haya errores de parseo**
  (lo decide así su `main`). Por eso los tests de rechazo comprueban el texto de
  error en lugar del código de retorno.
- **`check_key()` (`src/core/common/check.cpp`)**: comprobación de integridad del
  binario (CRC de una cadena embebida) con caducidad fijada en el **2029-12-31 23:00 UTC**.
  Si el CRC falla o la fecha ya pasó, el planificador termina con `exit(0)` sin plan y
  sin mensaje. Viene del código original y se mantiene tal cual; ningún test lo puede
  detectar mientras la fecha no venza.
- **Los dos flujos de `-t`**: el árbol de descomposición (`Root:`, `===`, `###`) y los
  avisos van por stderr, y las líneas `:action` del plan por stdout. Un
  `planner -t … > plan.txt` sin `2>&1` produce un fichero vacío; los tests usan el
  ayudante `run`, que une los dos flujos. `-t` emite el árbol también con dominios
  HDDL (`arbol_hddl`).
- **La salida `-x` de un dominio temporal no es determinista**: `start-date` y los
  `start`/`end` de cada primitiva se calculan con la hora actual, así que
  `salida_xml_temporal` comprueba la estructura (`<plan>`, `<tcnm>`, acciones y
  `</plan>`) y no el fichero byte a byte; `salida_xml` cubre el caso no temporal.
- El planificador es POSIX: la batería está pensada para Linux/WSL.
