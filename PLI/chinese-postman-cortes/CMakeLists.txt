cmake_minimum_required(VERSION 3.20)
project(chinese_postman_tcuts LANGUAGES CXX)

enable_testing()

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LEMON_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/optimization_v3/lemon/lemon-1.3.1")
if(NOT EXISTS "${LEMON_SOURCE_DIR}/lemon/list_graph.h")
  message(FATAL_ERROR "LEMON não foi encontrado em ${LEMON_SOURCE_DIR}.")
endif()
set(LEMON_ENABLE_GLPK OFF CACHE STRING "" FORCE)
set(LEMON_ENABLE_ILOG OFF CACHE STRING "" FORCE)
set(LEMON_ENABLE_COIN OFF CACHE STRING "" FORCE)
set(LEMON_ENABLE_SOPLEX OFF CACHE STRING "" FORCE)
set(LEMON_BUILD_BINARY_DIR "${CMAKE_BINARY_DIR}/lemon-build")
add_subdirectory("${LEMON_SOURCE_DIR}" "${LEMON_BUILD_BINARY_DIR}" EXCLUDE_FROM_ALL)

set(GUROBI_HOME "" CACHE PATH "Diretório da plataforma Gurobi (por exemplo, .../win64)")
if(NOT GUROBI_HOME)
  find_program(GUROBI_CLI NAMES gurobi_cl gurobi_cl.exe)
  if(GUROBI_CLI)
    get_filename_component(GUROBI_BIN_DIR "${GUROBI_CLI}" DIRECTORY)
    get_filename_component(GUROBI_HOME "${GUROBI_BIN_DIR}" DIRECTORY)
  elseif(DEFINED ENV{GUROBI_HOME})
    set(GUROBI_HOME "$ENV{GUROBI_HOME}")
  elseif(DEFINED ENV{GUROBI_DIR})
    set(GUROBI_HOME "$ENV{GUROBI_DIR}")
  endif()
endif()
if(NOT GUROBI_HOME)
  message(FATAL_ERROR "Gurobi não foi encontrado. Defina GUROBI_HOME para a pasta da plataforma.")
endif()
unset(GUROBI_INCLUDE_DIR CACHE)
unset(GUROBI_CPP_LIBRARY CACHE)
find_path(GUROBI_INCLUDE_DIR gurobi_c++.h HINTS "${GUROBI_HOME}" PATH_SUFFIXES include NO_DEFAULT_PATH)
find_library(GUROBI_CPP_LIBRARY NAMES gurobi_c++ HINTS "${GUROBI_HOME}" PATH_SUFFIXES lib NO_DEFAULT_PATH)
if(APPLE)
  file(GLOB GUROBI_CORE_CANDIDATES "${GUROBI_HOME}/lib/libgurobi[0-9]*.dylib")
elseif(WIN32)
  file(GLOB GUROBI_CORE_CANDIDATES "${GUROBI_HOME}/lib/gurobi[0-9]*.lib")
else()
  file(GLOB GUROBI_CORE_CANDIDATES "${GUROBI_HOME}/lib/libgurobi[0-9]*.so")
endif()
list(SORT GUROBI_CORE_CANDIDATES ORDER DESCENDING)
list(GET GUROBI_CORE_CANDIDATES 0 GUROBI_LIBRARY)
if(NOT GUROBI_INCLUDE_DIR OR NOT GUROBI_CPP_LIBRARY OR NOT GUROBI_LIBRARY)
  message(FATAL_ERROR "A instalação em GUROBI_HOME não contém os arquivos de desenvolvimento do Gurobi.")
endif()
add_library(Gurobi::gurobi INTERFACE IMPORTED)
target_include_directories(Gurobi::gurobi INTERFACE "${GUROBI_INCLUDE_DIR}")
target_link_libraries(Gurobi::gurobi INTERFACE "${GUROBI_CPP_LIBRARY}" "${GUROBI_LIBRARY}")

add_library(course_support STATIC
  vendor/optimization_v3/src/mygraphlib.cpp
  vendor/optimization_v3/src/geompack.cpp
  vendor/optimization_v3/src/myutils.cpp
  vendor/optimization_v3/src/mycolor.cpp
  vendor/optimization_v3/src/deprecated.cpp)
target_include_directories(course_support PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/vendor/optimization_v3/include"
  "${LEMON_SOURCE_DIR}"
  "${LEMON_BUILD_BINARY_DIR}")
target_link_libraries(course_support PUBLIC lemon Gurobi::gurobi)

add_executable(ex_chinese_postman_cuts src/ex_chinese_postman_cuts.cpp)
add_executable(generate_cpp_instance src/generate_cpp_instance.cpp)
target_link_libraries(ex_chinese_postman_cuts PRIVATE course_support)
target_link_libraries(generate_cpp_instance PRIVATE course_support)

# Exemplos de separação disponíveis para consulta; não são compilados por padrão.
function(add_reference_example target source)
  add_executable(${target} EXCLUDE_FROM_ALL "${source}")
  target_link_libraries(${target} PRIVATE course_support)
endfunction()
add_reference_example(reference_tsp vendor/optimization_v3/src/ex_tsp.cpp)
add_reference_example(reference_fractional_tsp vendor/optimization_v3/src/ex_fractional_tsp.cpp)
add_reference_example(reference_cvrp vendor/optimization_v3/src/ex_cvrp.cpp)
add_reference_example(reference_steiner vendor/optimization_v3/src/ex_steiner_undirected.cpp)

set(OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")
foreach(target ex_chinese_postman_cuts generate_cpp_instance reference_tsp reference_fractional_tsp reference_cvrp reference_steiner)
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUTPUT_DIR}")
  foreach(config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} "${OUTPUT_DIR}")
  endforeach()
endforeach()

# Um único verificador de lote; ele percorre todas as instâncias disponíveis.
add_test(NAME check_all_instances
  COMMAND "${CMAKE_COMMAND}"
    "-DEXECUTABLE=$<TARGET_FILE:ex_chinese_postman_cuts>"
    "-DINSTANCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/instances"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_all_instances.cmake")
set_tests_properties(check_all_instances PROPERTIES LABELS "chinese-postman")
