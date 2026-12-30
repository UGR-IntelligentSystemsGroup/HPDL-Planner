cmake_minimum_required(VERSION 3.20)
project(hpdl_planner LANGUAGES CXX)

# ---------------------------------------------------------------------------
# HPDL-Planner -- minimal build.
#
#   Requirements: cmake >= 3.20 + a C++23 compiler (g++ >= 13 / clang++ >= 17).
#   flex, bison and libfl-dev are NOT needed: parser.cpp/lexer.cpp are already
#   generados en src/input/grammar/generated/, y FlexLexer.h esta en
#   third_party/flex/.
#
#     cmake -S . -B build
#     cmake --build build -j
#     ./build/planner --help
#
#   Only if you modify the grammar (src/input/grammar/parser.yy or
#   src/input/grammar/lexer.ll) you have to regenerate the parser with flex+bison:
#     tools/regenerate_parser.sh
# ---------------------------------------------------------------------------

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GRAMMAR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/input/grammar")
set(GENERATED_DIR "${GRAMMAR_DIR}/generated")

# --- Check that generated/ matches the current grammar -----------------------
# (otherwise a parser that does not reflect the grammar would be compiled)
file(SHA256 "${GRAMMAR_DIR}/parser.yy" _hp)
file(SHA256 "${GRAMMAR_DIR}/lexer.ll"  _hl)
file(READ "${GENERATED_DIR}/grammar.sha256" _stamp)
string(STRIP "${_stamp}" _stamp)
if(NOT _stamp STREQUAL "${_hp} ${_hl}")
  message(FATAL_ERROR
    "La gramatica (parser.yy/lexer.ll) ha cambiado pero generated/ esta obsoleto.\n"
    "Regenera con:  tools/regenerate_parser.sh   (requiere flex y bison)")
endif()

# --- Sources ----------------------------------------------------------------
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

# The generated parser is versioned under grammar/generated and is added separately.
list(REMOVE_ITEM SOURCES
  "${GENERATED_DIR}/parser.cpp"
  "${GENERATED_DIR}/lexer.cpp")

# --- Embedded Python interpreter (optional) ----------------------------------
# AUTO: enabled only if the Python 3 development headers are present.
set(HPDL_PYTHON "AUTO" CACHE STRING "Soporte Python embebido: AUTO | ON | OFF")
set_property(CACHE HPDL_PYTHON PROPERTY STRINGS AUTO ON OFF)

set(HAVE_PYTHON FALSE)
if(HPDL_PYTHON STREQUAL "ON")
  find_package(Python3 REQUIRED COMPONENTS Development)
  set(HAVE_PYTHON TRUE)
elseif(HPDL_PYTHON STREQUAL "AUTO")
  find_package(Python3 COMPONENTS Development QUIET)
  if(Python3_Development_FOUND)
    set(HAVE_PYTHON TRUE)
  endif()
endif()

# pythonWrapper.cpp includes pyAPI/pyLiteral/pyUTable/pyTerm (a single translation
# unit), so those four must not be compiled separately: they would produce
# duplicate definitions at link time.
list(REMOVE_ITEM SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/python/pyAPI.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/python/pyLiteral.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/python/pyTerm.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/python/pyUTable.cpp")

if(NOT HAVE_PYTHON)
  list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/python/pythonWrapper.cpp")
endif()

add_executable(planner
  "${GENERATED_DIR}/parser.cpp"
  "${GENERATED_DIR}/lexer.cpp"
  ${SOURCES})

target_include_directories(planner PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src"              # -> #include "core/...", "input/...", "output/..."
  "${GENERATED_DIR}"                             # -> parser.hh
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/flex" # -> FlexLexer.h
  )

# Temporal constraint propagation network used by the planner.
target_compile_definitions(planner PRIVATE USE_AC3)

if(HAVE_PYTHON)
  target_compile_definitions(planner PRIVATE PYTHON_FOUND=1)
  target_link_libraries(planner PRIVATE Python3::Python)
  message(STATUS "Python embebido: ACTIVADO (Python ${Python3_VERSION})")
else()
  message(STATUS "Python embebido: desactivado (examples/bloques.hpdl no funcionara; "
                 "instala python3-dev y reconfigura, o usa -DHPDL_PYTHON=ON)")
endif()

# ---------------------------------------------------------------------------
# Tests (integration, no external dependencies)
#   cmake --build build && ctest --test-dir build --output-on-failure
#   o directamente:  tests/run_tests.sh build/planner
# ---------------------------------------------------------------------------
option(HPDL_BUILD_TESTS "Registrar la bateria de tests en CTest" ON)

if(HPDL_BUILD_TESTS)
  enable_testing()
  set(HPDL_TESTS
    binario_existe ayuda sin_argumentos parse_blocks parse_move
    plan_blocks plan_move plan_hddl plan_hddl_const plan_goal_hddl plan_iteracion plan_over_all plan_over_all_and ciclo_sin_avance parse_hddl plan_bloques determinismo
    plan_hddl_constraints lack_hddl_constraints
    plan_goal_or lack_goal_or plan_goal_exists lack_goal_exists
    plan_goal_check lack_goal_check goal_unsupported_error
    plan_numeric_hddl plan_numeric_arith_hddl
    plan_durative_hddl plan_durative_numeric_hddl plan_timed_initial_hddl
    hddl_durative_section_read hddl_ordering_empty_no_warn
    plan_derived_hddl hddl_derived_undeclared plan_derived_numeric_hddl
    hddl_unknown_domain_section_warns
    plan_hddl_constraint_typeof lack_hddl_constraint_typeof
    plan_hddl_ordering_angle lack_hddl_ordering_angle hddl_ordering_forms
    plan_hddl_ordering_single_angle lack_hddl_ordering_single_angle
    plan_hddl_ordering_single_prefix lack_hddl_ordering_single_prefix hddl_ordering_problem_single
    hddl_ordering_bad_shape_warns hddl_constraint_boolean hddl_htn_constraints
    hddl_constraint_unsupported_warns boolean_negation_engine
    plan_hddl_when_effect hddl_when_effect_without_requirement plan_hddl_forall_effect hddl_nested_effects
    hddl_method_effect_warns hddl_unknown_fields_warn hddl_both_subtasks_error
    hddl_inline_tree
    plan_hddl_head_const lack_hddl_head_const plan_hddl_narrow_sort lack_hddl_narrow_sort
    plan_hddl_method_param_shadow lack_hddl_method_param_shadow
    plan_hddl_htn_params lack_hddl_htn_params
    plan_hddl_types_multi lack_hddl_types_multi
    plan_hddl_htn_goal lack_hddl_htn_goal
    rechaza_goal_plano rechaza_sintaxis rechaza_dominio_incorrecto
    salida_texto salida_xml salida_xml_temporal salida_json arbol arbol_hddl
    format_output format_output_repeat
    format_output_order panda_valida search_dfs_por_defecto search_desconocida
    includes_resueltos gramatica_sincronizada sin_python2 layout
    sin_flex_bison_en_cmake parser_reproducible sin_bridge sin_arbol_viejo
    sin_hpdl_anidado estandar_cpp23 sin_idioms_cpp98 sin_check_key sin_codigo_muerto plan_undo_readd plan_method_no_subtasks plan_dup_agenda tree_numbering)
  foreach(t ${HPDL_TESTS})
    add_test(NAME ${t}
             COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.sh"
                          "$<TARGET_FILE:planner>" ${t})
    set_tests_properties(${t} PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()

  # 'make check' builds and runs the whole test battery
  add_custom_target(check
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
    DEPENDS planner
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    USES_TERMINAL)

  # Functional verification in Python: besides checking that the binary responds,
  # it checks that the plans are applicable and reach the goal, and that the
  # recursive IPC 2020 instance terminates. It is registered only if Python 3 is present.
  find_program(HPDL_PYTHON3 NAMES python3 python)
  if(HPDL_PYTHON3)
    add_test(NAME py_siadex
             COMMAND "${HPDL_PYTHON3}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_siadex.py"
                     --planner $<TARGET_FILE:planner>)
  endif()
endif()

install(TARGETS planner RUNTIME DESTINATION bin)
