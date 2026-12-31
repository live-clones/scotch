## Copyright 2014-2016,2021,2022,2024-2026 IPB, Universite de Bordeaux, INRIA & CNRS
##
## This file is part of the Scotch software package for static mapping,
## graph partitioning and sparse matrix ordering.
##
## This software is governed by the CeCILL-C license under French law
## and abiding by the rules of distribution of free software. You can
## use, modify and/or redistribute the software under the terms of the
## CeCILL-C license as circulated by CEA, CNRS and INRIA at the following
## URL: "http://www.cecill.info".
##
## As a counterpart to the access to the source code and rights to copy,
## modify and redistribute granted by the license, users are provided
## only with a limited warranty and the software's author, the holder of
## the economic rights, and the successive licensors have only limited
## liability.
##
## In this respect, the user's attention is drawn to the risks associated
## with loading, using, modifying and/or developing or reproducing the
## software by the user in light of its specific status of free software,
## that may mean that it is complicated to manipulate, and that also
## therefore means that it is reserved for developers and experienced
## professionals having in-depth computer knowledge. Users are therefore
## encouraged to load and test the software's suitability as regards
## their requirements in conditions enabling the security of their
## systems and/or data to be ensured and, more generally, to use and
## operate it in the same conditions as regards security.
##
## The fact that you are presently reading this means that you have had
## knowledge of the CeCILL-C license and that you accept its terms.
##
############################################################
##                                                        ##
##   AUTHORS    : Marc FUENTES                            ##
##                Florent PRUVOST                         ##
##                Cedric LACHAT                           ##
##                Amaury JACQUES                          ##
##                Xavier MULLER                           ##
##                Francois PELLEGRINI                     ##
##                                                        ##
##   FUNCTION   : Secondary configuration file for CMake  ##
##                                                        ##
##   DATES      : # Version 6.0  : from : 01 sep 2014     ##
##                                 to     01 sep 2021     ##
##                # Version 7.0  : from : 01 sep 2021     ##
##                                 to     28 dec 2026     ##
##                # Version 7.1  : from : 15 may 2026     ##
##                                 to     28 dec 2026     ##
##                                                        ##
############################################################

cmake_minimum_required(VERSION 3.14)
project(scotch-check)

set(PROJECT_IS_TOP_LEVEL OFF) # PROJECT_IS_TOP_LEVEL set by default with cmake >= 3.21
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(PROJECT_IS_TOP_LEVEL ON)
endif()

if(PROJECT_IS_TOP_LEVEL)
  # Add module directory
  list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/Modules)

  set(MPI_DETERMINE_LIBRARY_VERSION ON)
  find_package(SCOTCH 7.0.19 REQUIRED) # standalone test supported from v7.0.19

  enable_testing()
  set(SCOTCH_BUILD_EXECUTABLES ${SCOTCH_EXECUTABLES_FOUND})
  set(BUILD_PTSCOTCH ${SCOTCH_PTSCOTCH_FOUND})
  set(BUILD_LIBESMUMPS ${SCOTCH_LIBESMUMPS_FOUND})
  set(BUILD_LIBSCOTCHMETIS ${SCOTCH_LIBSCOTCH_METIS_FOUND})
  set(BUILD_FORTRAN OFF)

  add_definitions(-DSCOTCH_RENAME)
  add_definitions(-DINTSIZE${SCOTCH_INTSIZE})
  add_definitions(-DIDXSIZE${SCOTCH_IDXSIZE})

  # Threads definitions are not exported by the installed targets
  if(SCOTCH_THREADS)
    add_definitions(-DCOMMON_PTHREAD -DSCOTCH_PTHREAD)
    if(CMAKE_USE_WIN32_THREADS_INIT)
      add_definitions(-DCOMMON_THREAD_WIN32)
    endif()
    include(CheckPthreadAffinity)
    if(PTHREAD_AFFINITY_LINUX_OK)
      add_definitions(-DCOMMON_PTHREAD_AFFINITY_LINUX)
    endif()
  endif()

  # Determinism definitions are not exported by the installed targets
  if(SCOTCH_DETERMINISTIC STREQUAL FULL)
    add_definitions(-DCOMMON_RANDOM_FIXED_SEED -DSCOTCH_DETERMINISTIC)
  elseif(SCOTCH_DETERMINISTIC STREQUAL FIXED_SEED)
    add_definitions(-DCOMMON_RANDOM_FIXED_SEED)
  endif()
endif()

# Set directory aliases
set(dat ${CMAKE_CURRENT_SOURCE_DIR}/data)
set(tgt ${CMAKE_CURRENT_SOURCE_DIR}/../../tgt)
set(dev_null /dev/null)

# Output test executables in their own directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

# Set mpiexec flags

if(BUILD_PTSCOTCH)
  message(STATUS "Found ${MPI_C_LIBRARY_VERSION_STRING}")
  string(REGEX MATCH "\(Open MPI\)+" found_suite ${MPI_C_LIBRARY_VERSION_STRING})
  if(NOT ${found_suite} STREQUAL "")
    message(STATUS "Found OpenMPI: using '--oversubscribe' policy for testing")
    set(MPIEXEC_PREFLAGS ${MPIEXEC_PREFLAGS} "--oversubscribe" "--mca" "mpi_yield_when_idle" "1")
  endif()
  string(REGEX MATCH "\(Intel\)+" found_suite ${MPI_C_LIBRARY_VERSION_STRING})
  if(NOT ${found_suite} STREQUAL "")
    message(STATUS "Found Intel MPI: using '-genv=I_MPI_PIN_DOMAIN=core' for testing")
    set(MPIEXEC_PREFLAGS ${MPIEXEC_PREFLAGS} -genv=I_MPI_PIN_DOMAIN=core)
  endif()
  string(REPLACE ";" " " MPIEXEC_PREFLAGS_STR "${MPIEXEC_PREFLAGS}")

  # MPI definitions not exported by the installed targets
  get_target_property(MPI_THREAD_MULTIPLE SCOTCH::ptscotch MPI_THREAD_MULTIPLE)
  if(MPI_THREAD_MULTIPLE)
    add_definitions(-DSCOTCH_PTHREAD_MPI)
  endif()
endif()

# Macro to add quickly a Scotch test executable

function(add_test_scotch)
  add_executable(${ARGV0} ${ARGV0}.c)
  target_link_libraries(${ARGV0} PRIVATE SCOTCH::scotch SCOTCH::scotcherr)
  target_include_directories(${ARGV0} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

  if(${ARGC} GREATER_EQUAL 2)
    add_test(NAME ${ARGV0} COMMAND ${ARGV0})
  endif()
endfunction(add_test_scotch)

# Macro to suffix a fortran test file

function(suffix_fortran_file src)
  get_filename_component(file_we ${src} NAME_WLE)
  add_custom_command(OUTPUT
    ${CMAKE_CURRENT_BINARY_DIR}/${file_we}.tmp
    COMMAND
    $<TARGET_FILE:dummysizes> "-s${SCOTCH_NAME_SUFFIX}"
    ${CMAKE_CURRENT_SOURCE_DIR}/${file_we}.in
    ${CMAKE_CURRENT_BINARY_DIR}/${file_we}.tmp
    DEPENDS
    dummysizes
    DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/${src}
    COMMENT "Generate ${file_we}.tmp")

  add_custom_target(${file_we}_tmp ALL
    DEPENDS
    "${CMAKE_CURRENT_BINARY_DIR}/${file_we}.tmp")

  file(WRITE
    "${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_sed_${file_we}.cmake"
"
file(READ \"${file_we}.tmp\" FILE_CONTENTS)
string(REGEX REPLACE \"SCOTCHMETISNAMEFU[ \\t\\r\\n]*\\\\(([A-Za-z0-9_]*)\\\\)\" \"${SCOTCH_METIS_PREFIXFU}\\\\1\" FILE_CONTENTS \"\${FILE_CONTENTS}\")
file(WRITE \"\${CMAKE_CURRENT_BINARY_DIR}/${file_we}\" \"\${FILE_CONTENTS}\")
"
)

  add_custom_command(
    OUTPUT
      ${CMAKE_CURRENT_BINARY_DIR}/${file_we}
    COMMAND
      ${CMAKE_COMMAND} -P ${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_sed_${file_we}.cmake
    DEPENDS
      ${file_we}_tmp
      ${CMAKE_CURRENT_BINARY_DIR}/${file_we}.tmp
      ${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_sed_${file_we}.cmake
    COMMENT "Generate ${file_we}"
  )
  add_custom_target(${file_we}_src ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/${file_we})
endfunction(suffix_fortran_file)

# Bash needed for running some tests

include(FindUnixCommands)

#######################################
#  Tests of the sequential libraries  #
#######################################

# test_common_crc

add_test_scotch(test_common_crc 1)

# test_common_file_compress

add_test_scotch(test_common_file_compress)
set(_map_bz2 "BZIP2")
set(_map_gz "ZLIB")
set(_map_lzma "LIBLZMA")
foreach(ext "bz2" "gz" "lzma")
  if(${_map_${ext}}_FOUND)
    set(cur ${CMAKE_CURRENT_BINARY_DIR})
    add_test(NAME test_common_file_compress_${ext} COMMAND ${BASH} -c
      "'$<TARGET_FILE:test_common_file_compress>' ${dat}/bump_b1.grf ${cur}/bump_b1.grf.${ext} && \
      '$<TARGET_FILE:test_common_file_compress>' ${cur}/bump_b1.grf.${ext} ${cur}/bump_b1_from_${ext}.grf && \
      '${CMAKE_COMMAND}' -E compare_files ${cur}/bump_b1_from_${ext}.grf ${dat}/bump_b1.grf")
  endif(${_map_${ext}}_FOUND)
endforeach()

# test_common_random

add_test_scotch(test_common_random)

add_test(NAME test_common_random COMMAND ${BASH} -c
        "'$<TARGET_FILE:test_common_random>' ${CMAKE_CURRENT_BINARY_DIR}/rand.dat 0 && \
         '$<TARGET_FILE:test_common_random>' ${CMAKE_CURRENT_BINARY_DIR}/rand.dat 1")

# test_common_thread

add_test_scotch(test_common_thread 1)

# test_arch_deco

add_test_scotch(test_arch_deco)

add_test(NAME test_arch_deco_1 COMMAND test_arch_deco 5 1)

add_test(NAME test_arch_deco_2 COMMAND test_arch_deco 5 0.5)

add_test(NAME test_arch_deco_3 COMMAND test_arch_deco 9 0.34)

# test_fibo

add_test_scotch(test_fibo 1)

# Test EsMumps

if(BUILD_LIBESMUMPS AND NOT USE_SUFFIX)
  add_executable(test_libesmumps test_libesmumps.c)
  target_include_directories(test_libesmumps PRIVATE ${GENERATED_INCLUDE_DIR})
  target_link_libraries(test_libesmumps SCOTCH::scotch SCOTCH::esmumps SCOTCH::scotcherr)
  add_test(NAME test_libesmumps_1 COMMAND $<TARGET_FILE:test_libesmumps> ${dat}/bump.grf)
  add_test(NAME test_libesmumps_2 COMMAND $<TARGET_FILE:test_libesmumps> ${dat}/bump_imbal_32.grf)
endif(BUILD_LIBESMUMPS AND NOT USE_SUFFIX)

# Test Scotch Fortran API

if (BUILD_FORTRAN)
  foreach(tst_ftn scotch_mesh_build)
    suffix_fortran_file(test_${tst_ftn}_f.f90.in)
    add_executable(test_${tst_ftn}_f ${CMAKE_CURRENT_BINARY_DIR}/test_${tst_ftn}_f.f90)
    target_link_libraries(test_${tst_ftn}_f SCOTCH::scotch SCOTCH::scotcherr)
    add_test(NAME test_${tst_ftn}_f COMMAND test_${tst_ftn}_f)
  endforeach()
endif(BUILD_FORTRAN)

# Test libScotchMeTiS
if(BUILD_LIBSCOTCHMETIS)
  # Manage prefix
  if(NOT SCOTCH_METIS_PREFIXFU)
    if(NOT SCOTCH_METIS_PREFIX)
      set(SCOTCH_METIS_PREFIXFU "")
    else()
      set(SCOTCH_METIS_PREFIXFU "SCOTCHF")
    endif(NOT SCOTCH_METIS_PREFIX)
  endif(NOT SCOTCH_METIS_PREFIXFU)
  if (BUILD_FORTRAN)
    foreach(tst_ftn libmetis_dual)
      suffix_fortran_file(test_${tst_ftn}_f.f90.in)
    endforeach()
  endif(BUILD_FORTRAN)
  foreach(version 3 5)
    add_executable(test_libmetisv${version} test_libmetis.c)
    target_compile_definitions(test_libmetisv${version} PRIVATE SCOTCH_METIS_VERSION=${version})
    target_include_directories(test_libmetisv${version} PRIVATE ${GENERATED_INCLUDE_DIR})
    target_link_libraries(test_libmetisv${version} SCOTCH::scotchmetisv${version} SCOTCH::scotch SCOTCH::scotcherr)

    add_test(NAME test_libmetisv${version}_1 COMMAND $<TARGET_FILE:test_libmetisv${version}> ${dat}/bump.grf)

    add_test(NAME test_libmetisv${version}_2 COMMAND $<TARGET_FILE:test_libmetisv${version}> ${dat}/bump_b1.grf)

    add_test(NAME test_libmetisv${version}_3 COMMAND $<TARGET_FILE:test_libmetisv${version}> ${dat}/bump_imbal_32.grf)

    add_test(NAME test_libmetisv${version}_4 COMMAND $<TARGET_FILE:test_libmetisv${version}> ${dat}/m4x4_b1_elv.grf)

    add_executable(test_libmetis_dualv${version} test_libmetis_dual.c)
    target_compile_definitions(test_libmetis_dualv${version} PRIVATE SCOTCH_METIS_VERSION=${version})
    target_include_directories(test_libmetis_dualv${version} PRIVATE ${GENERATED_INCLUDE_DIR})
    target_link_libraries(test_libmetis_dualv${version} SCOTCH::scotchmetisv${version} SCOTCH::scotch SCOTCH::scotcherr)

    add_test(NAME test_libmetis_dualv${version} COMMAND test_libmetis_dualv${version})

    add_test(NAME test_libmetis_dualv${version}_2 COMMAND test_libmetis_dualv${version} 1)

    if(BUILD_FORTRAN)
      foreach(tst_ftn libmetis_dual)
        add_executable(test_${tst_ftn}_f_v${version} ${CMAKE_CURRENT_BINARY_DIR}/test_${tst_ftn}_f.f90)
        target_compile_definitions(test_${tst_ftn}_f_v${version} PRIVATE SCOTCH_METIS_VERSION=${version})
        target_include_directories(test_${tst_ftn}_f_v${version} PRIVATE ${GENERATED_INCLUDE_DIR})
        target_link_libraries(test_${tst_ftn}_f_v${version} SCOTCH::scotchmetisv${version} SCOTCH::scotch SCOTCH::scotcherr)
        add_test(NAME test_${tst_ftn}_f_v${version} COMMAND test_${tst_ftn}_f_v${version})
      endforeach()
    endif()
  endforeach(version 3 5)
endif(BUILD_LIBSCOTCHMETIS)

# test_scotch_arch

add_test_scotch(test_scotch_arch)

add_test(NAME test_scotch_arch COMMAND test_scotch_arch arch.tgt)

# test_scotch_arch_build

add_test_scotch(test_scotch_arch_build)

add_test(NAME test_scotch_arch_build COMMAND test_scotch_arch_build arch3.tgt)

# test_scotch_arch_deco

add_test_scotch(test_scotch_arch_deco)

add_test(NAME test_scotch_arch_deco COMMAND test_scotch_arch_deco ${dat}/m4x4.grf arch2.tgt)

# test_scotch_context

add_test_scotch(test_scotch_context)

add_test(NAME test_scotch_context COMMAND test_scotch_context ${dat}/bump_b1.grf)
if(Threads_FOUND)
  target_link_libraries(test_scotch_context PRIVATE Threads::Threads ${THREADS_PTHREADS_WIN32_LIBRARY})
endif(Threads_FOUND)

# test_geom_load

add_test_scotch(test_scotch_geom_load)

add_test(NAME test_scotch_geom_load_1 COMMAND test_scotch_geom_load g ${dat}/bump.grf ${dat}/bump.xyz)

add_test(NAME test_scotch_geom_load_2 COMMAND test_scotch_geom_load g ${dat}/bump_sub.grf ${dat}/bump.xyz)

add_test(NAME test_scotch_geom_load_3 COMMAND test_scotch_geom_load m ${dat}/m2_3_2.msh ${dat}/m2_3_2.xyz)

# test_graph_coarsen

add_test_scotch(test_scotch_graph_coarsen)

add_test(NAME test_scotch_graph_coarsen_1 COMMAND test_scotch_graph_coarsen ${dat}/bump.grf)

add_test(NAME test_scotch_graph_coarsen_2 COMMAND test_scotch_graph_coarsen ${dat}/bump_b100000.grf)

# test_graph_color

add_test_scotch(test_scotch_graph_color)

add_test(NAME test_scotch_graph_color_1 COMMAND test_scotch_graph_color ${dat}/bump.grf)

add_test(NAME test_scotch_graph_color_2 COMMAND test_scotch_graph_color ${dat}/bump_b100000.grf)

# test_graph_connected

add_test_scotch(test_scotch_graph_connected)

add_test(NAME test_scotch_graph_connected_1 COMMAND test_scotch_graph_connected ${dat}/bump.grf)

add_test(NAME test_scotch_graph_connected_2 COMMAND test_scotch_graph_connected ${dat}/bump_b100000.grf)

add_test(NAME test_scotch_graph_connected_3 COMMAND test_scotch_graph_connected ${dat}/m4x4_b1_elv.grf)

add_test(NAME test_scotch_graph_connected_4 COMMAND test_scotch_graph_connected ${dat}/compress-coarsen.grf)

add_test(NAME test_scotch_graph_connected_5 COMMAND test_scotch_graph_connected ${dat}/disconnected.grf)

# test_graph_diam

add_test_scotch(test_scotch_graph_diam)

add_test(NAME test_scotch_graph_diam_1 COMMAND test_scotch_graph_diam ${dat}/bump.grf)

add_test(NAME test_scotch_graph_diam_2 COMMAND test_scotch_graph_diam ${dat}/m16x16_b1.grf)

add_test(NAME test_scotch_graph_diam_3 COMMAND test_scotch_graph_diam ${dat}/p2-p2.grf)

add_test(NAME test_scotch_graph_diam_4 COMMAND test_scotch_graph_diam ${dat}/bump_b100000.grf)

# test_graph_dump

if(SCOTCH_BUILD_EXECUTABLES)
  add_custom_command(OUTPUT m16x16_b1.c
    COMMAND $<TARGET_FILE:SCOTCH::gdump> -ptest ${dat}/m16x16_b1.grf ${CMAKE_CURRENT_BINARY_DIR}/m16x16_b1.c)

  # Concatenation script ("cmake -E cat" requires CMake 3.18)
  file(WRITE
    "${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_cat_test_scotch_graph_dump2.cmake"
"
file(READ \"${CMAKE_CURRENT_SOURCE_DIR}/test_scotch_graph_dump.c\" FILE_CONTENTS)
file(READ \"${CMAKE_CURRENT_BINARY_DIR}/m16x16_b1.c\" FILE_CONTENTS_2)
file(WRITE \"${CMAKE_CURRENT_BINARY_DIR}/test_scotch_graph_dump2.c\" \"\${FILE_CONTENTS}\${FILE_CONTENTS_2}\")
"
  )

  add_custom_command(OUTPUT test_scotch_graph_dump2.c
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_cat_test_scotch_graph_dump2.cmake
    DEPENDS
      ${CMAKE_CURRENT_SOURCE_DIR}/test_scotch_graph_dump.c
      ${CMAKE_CURRENT_BINARY_DIR}/m16x16_b1.c
      ${CMAKE_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/CMakeTmp/cmake_cat_test_scotch_graph_dump2.cmake)

  add_test_scotch(test_scotch_graph_dump2)

  add_test(NAME test_scotch_graph_dump COMMAND ${BASH} -c
    "'$<TARGET_FILE:test_scotch_graph_dump2>' 'm16x16_b1_dump2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files '${dat}/m16x16_b1.grf' m16x16_b1_dump2.grf")
endif(SCOTCH_BUILD_EXECUTABLES)

# test_graph_induce

add_test_scotch(test_scotch_graph_induce)

add_test(NAME test_scotch_graph_induce_1 COMMAND test_scotch_graph_induce ${dat}/bump.grf)

add_test(NAME test_scotch_graph_induce_2 COMMAND test_scotch_graph_induce ${dat}/bump_b100000.grf)

# test_scotch_graph_map

add_test_scotch(test_scotch_graph_map)

add_test(NAME test_scotch_graph_map_1 COMMAND test_scotch_graph_map ${dat}/m4x4.grf)

add_test(NAME test_scotch_graph_map_2 COMMAND test_scotch_graph_map ${dat}/m4x4_b100000.grf)

add_test(NAME test_scotch_graph_map_3 COMMAND test_scotch_graph_map ${dat}/m16x16.grf)

add_test(NAME test_scotch_graph_map_4 COMMAND test_scotch_graph_map ${dat}/m16x16_b100000.grf)

# test_scotch_graph_map_cn

add_test_scotch(test_scotch_graph_map_cn)

add_test(NAME test_scotch_graph_map_cn_1 COMMAND test_scotch_graph_map_cn ${dat}/bump.grf)

add_test(NAME test_scotch_graph_map_cn_2 COMMAND test_scotch_graph_map_cn ${dat}/bump_b100000.grf)

add_test(NAME test_scotch_graph_map_cn_3 COMMAND test_scotch_graph_map_cn ${dat}/m16x16_b100000_v.grf)

add_test(NAME test_scotch_graph_map_cn_4 COMMAND test_scotch_graph_map_cn ${dat}/compress-coarsen.grf)

# test_scotch_graph_map_copy

add_test_scotch(test_scotch_graph_map_copy)

add_test(NAME test_scotch_graph_map_copy_1 COMMAND test_scotch_graph_map_copy ${dat}/bump.grf)

add_test(NAME test_scotch_graph_map_copy_2 COMMAND test_scotch_graph_map_copy ${dat}/bump_b100000.grf)

# test_scotch_graph_order

add_test_scotch(test_scotch_graph_order)

add_test(NAME test_scotch_graph_order_1 COMMAND test_scotch_graph_order ${dat}/bump.grf)

add_test(NAME test_scotch_graph_order_2 COMMAND test_scotch_graph_order ${dat}/bump_b100000.grf)

# test_scotch_graph_part_ovl

add_test_scotch(test_scotch_graph_part_ovl)

add_test(NAME test_scotch_graph_part_ovl_1 COMMAND test_scotch_graph_part_ovl 4 ${dat}/m16x16.grf ${dev_null})

add_test(NAME test_scotch_graph_part_ovl_2 COMMAND test_scotch_graph_part_ovl 4 ${dat}/m16x16_b100000.grf ${dev_null})

# test_scotch_mesh_graph

add_test_scotch(test_scotch_mesh_graph)

add_test(NAME test_scotch_mesh_graph COMMAND test_scotch_mesh_graph ${dat}/ship001.msh)

# test_scotch_graph_quotient
add_test_scotch(test_scotch_graph_quotient)
add_test(NAME test_scotch_graph_quotient_1 COMMAND test_scotch_graph_quotient ${dat}/bump.grf 5)
add_test(NAME test_scotch_graph_quotient_2 COMMAND test_scotch_graph_quotient ${dat}/bump.grf 5000)
add_test(NAME test_scotch_graph_quotient_3 COMMAND test_scotch_graph_quotient ${dat}/bump_b100000.grf 5)
add_test(NAME test_scotch_graph_quotient_4 COMMAND test_scotch_graph_quotient ${dat}/m4x4_b1_elv.grf 3)
add_test(NAME test_scotch_graph_quotient_5 COMMAND test_scotch_graph_quotient ${dat}/m16x16_b100000_v.grf 40)

# test_strat_seq

add_test_scotch(test_strat_seq 1)

#####################################
#  Tests of the parallel libraries  #
#####################################

if(BUILD_PTSCOTCH)
  # Macro to add quickly a PT-Scotch test executable
  function(add_exec_ptscotch)
    add_executable(${ARGV0} ${ARGV0}.c)
    target_link_libraries(${ARGV0} SCOTCH::ptscotch SCOTCH::ptscotcherr)
  endfunction(add_exec_ptscotch)

  function(add_test_ptscotch)
    set(args ${ARGV})
    list(REMOVE_AT args 0) # in place of POP_FRONT which is available only for cmake >3.15
    string(REGEX REPLACE "^(.+)/data/(.+)\\.grf" "\\2" arg_ext ${args})

    add_test(NAME ${ARGV0}_${arg_ext} COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:${ARGV0}> ${args})
  endfunction(add_test_ptscotch)

  # test_strat_par

  add_exec_ptscotch(test_strat_par)
  add_test(NAME test_strat_par COMMAND test_strat_par)

  # test_scotch_arch_load_mpi

  add_exec_ptscotch(test_scotch_arch_load_mpi)

  add_test(NAME test_scotch_arch_load_mpi_k32_k16 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_arch_load_mpi> ${tgt}/k32.tgt ${tgt}/k16.tgt)

  add_test(NAME test_scotch_arch_load_mpi_m16x16_h5 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_arch_load_mpi> ${tgt}/m16x16.tgt ${tgt}/h5.tgt)

  # test_scotch_dgraph_band

  add_exec_ptscotch(test_scotch_dgraph_band)

  add_test_ptscotch(test_scotch_dgraph_band ${dat}/bump.grf test_scotch_dgraph_band_bump.map)

  add_test_ptscotch(test_scotch_dgraph_band ${dat}/bump_b100000.grf test_scotch_dgraph_band_bump_b100000.map)

  # test_scotch_dgraph_coarsen

  add_exec_ptscotch(test_scotch_dgraph_coarsen)

  add_test_ptscotch(test_scotch_dgraph_coarsen ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_coarsen ${dat}/bump_b100000.grf)

  add_test_ptscotch(test_scotch_dgraph_coarsen ${dat}/m4x4_b1.grf)

  # test_scotch_dgraph_connected

  add_exec_ptscotch(test_scotch_dgraph_connected)

  add_test_ptscotch(test_scotch_dgraph_connected ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_connected ${dat}/bump_b100000.grf)

  add_test_ptscotch(test_scotch_dgraph_connected ${dat}/m4x4_b1.grf)

  # test_scotch_dgraph_order

  add_exec_ptscotch(test_scotch_dgraph_order)

  add_test_ptscotch(test_scotch_dgraph_order ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_order ${dat}/bump_b100000.grf)

  add_test_ptscotch(test_scotch_dgraph_order ${dat}/m4x4_b1.grf)

  add_test(NAME test_scotch_dgraph_order_bump_np8 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 8 $<TARGET_FILE:test_scotch_dgraph_order> ${dat}/bump.grf)

  # test_scotch_dgraph_check

  add_exec_ptscotch(test_scotch_dgraph_check)

  add_test_ptscotch(test_scotch_dgraph_check ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_check ${dat}/bump_b100000.grf)

  # test_scotch_dgraph_grow

  add_exec_ptscotch(test_scotch_dgraph_grow)

  add_test_ptscotch(test_scotch_dgraph_grow ${dat}/bump.grf test_scotch_dgraph_grow.map)

  add_test_ptscotch(test_scotch_dgraph_grow ${dat}/bump_b100000.grf test_scotch_dgraph_grow_bump_b100000.map)

  # test_scotch_dgraph_induce

  add_exec_ptscotch(test_scotch_dgraph_induce)

  add_test_ptscotch(test_scotch_dgraph_induce ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_induce ${dat}/bump_b100000.grf)

  # test_scotch_dgraph_map_build

  add_exec_ptscotch(test_scotch_dgraph_map_build)

  add_test_ptscotch(test_scotch_dgraph_map_build ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_map_build ${dat}/bump_b100000.grf)

  # test_scotch_dgraph_map_cn

  add_exec_ptscotch(test_scotch_dgraph_map_cn)

  add_test_ptscotch(test_scotch_dgraph_map_cn ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_map_cn ${dat}/bump_b100000.grf)

  # test_scotch_dgraph_quotient

  add_exec_ptscotch(test_scotch_dgraph_quotient)

  add_test(NAME test_scotch_dgraph_quotient_5 COMMAND ${BASH} -c
    "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_dgraph_quotient> '${dat}/bump.grf' 5 'quotient_5_bump.grf' 'quotient_5_bump2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files 'quotient_5_bump.grf' quotient_5_bump2.grf")

  add_test(NAME test_scotch_dgraph_quotient_5000 COMMAND ${BASH} -c
    "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_dgraph_quotient> '${dat}/bump.grf' 5000 'quotient_5000_bump.grf' 'quotient_5000_bump2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files 'quotient_5000_bump.grf' quotient_5000_bump2.grf")

  add_test(NAME test_scotch_dgraph_quotient_b100000_5 COMMAND ${BASH} -c
    "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_dgraph_quotient> '${dat}/bump_b100000.grf' 5 'quotient_5_bump_b100000.grf' 'quotient_5_bump_b100000_2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files 'quotient_5_bump_b100000.grf' quotient_5_bump_b100000_2.grf")

  add_test(NAME test_scotch_dgraph_quotient_m4x4_b1_2 COMMAND ${BASH} -c
    "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_dgraph_quotient> '${dat}/m4x4_b1.grf' 2 'quotient_2_m4x4_b1.grf' 'quotient_2_m4x4_b1_2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files 'quotient_2_m4x4_b1.grf' quotient_2_m4x4_b1_2.grf")

  add_test(NAME test_scotch_dgraph_quotient_m4x4_b1_elv_3 COMMAND ${BASH} -c
    "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:test_scotch_dgraph_quotient> '${dat}/m4x4_b1_elv.grf' 3 'quotient_3_m4x4_b1_elv.grf' 'quotient_3_m4x4_b1_elv_2.grf' && \
     '${CMAKE_COMMAND}' -E compare_files 'quotient_3_m4x4_b1_elv.grf' quotient_3_m4x4_b1_elv_2.grf")

  # test_scotch_dgraph_redist

  add_exec_ptscotch(test_scotch_dgraph_redist)

  add_test_ptscotch(test_scotch_dgraph_redist ${dat}/bump.grf)

  add_test_ptscotch(test_scotch_dgraph_redist ${dat}/bump_b100000.grf)

  if(BUILD_LIBSCOTCHMETIS)
    set(version 3)

    add_executable(test_libparmetisv${version} test_libparmetis.c)
    set_target_properties(test_libparmetisv${version} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    target_compile_definitions(test_libparmetisv${version} PRIVATE SCOTCH_METIS_VERSION=${version})
    target_include_directories(test_libparmetisv${version} PRIVATE ${GENERATED_INCLUDE_DIR})
    target_link_libraries(test_libparmetisv${version} SCOTCH::ptscotchparmetisv${version} SCOTCH::ptscotch SCOTCH::ptscotcherr)

    add_test(NAME test_libparmetisv${version}_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:test_libparmetisv${version}> ${dat}/bump.grf)
    add_test(NAME test_libparmetisv${version}_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:test_libparmetisv${version}> ${dat}/bump_b1.grf)
    add_test(NAME test_libparmetisv${version}_3 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:test_libparmetisv${version}> ${dat}/bump_imbal_32.grf)

    if(SCOTCH_BUILD_EXECUTABLES)
      # Small test (procnbr, baseval, noconbr) = (3, 1, 2)
      add_test(NAME parmetis_mesh2dual_small COMMAND ${BASH} -c
        "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::adm2dgr> -c2 '${dat}/small3-%r.adm' small3-%r.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/small3-0.dgr' small3-0.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/small3-1.dgr' small3-1.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/small3-2.dgr' small3-2.dgr")
      # Larger test (procnbr, baseval, noconbr) = (4, 0, 3)
      add_test(NAME parmetis_mesh2dual_larger COMMAND ${BASH} -c
        "${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:SCOTCH::adm2dgr> -c3 '${dat}/ship001-%r.adm' ship001-%r.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/ship001-0.dgr' ship001-0.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/ship001-1.dgr' ship001-1.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/ship001-2.dgr' ship001-2.dgr && \
         '${CMAKE_COMMAND}' -E compare_files '${dat}/ship001-3.dgr' ship001-3.dgr")
    endif()
  endif(BUILD_LIBSCOTCHMETIS)
endif(BUILD_PTSCOTCH)

######################################
#  Tests of the sequential programs  #
######################################

if(SCOTCH_BUILD_EXECUTABLES)
  # check_prog_acpl

  add_test(NAME amk_acpl_1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::amk_m2>' 5 12 | '$<TARGET_FILE:SCOTCH::acpl>' | '$<TARGET_FILE:SCOTCH::atst>'")
  add_test(NAME amk_acpl_2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::amk_grf>' ${dat}/m4x4.grf | '$<TARGET_FILE:SCOTCH::acpl>' | '$<TARGET_FILE:SCOTCH::atst>'")
  add_test(NAME amk_acpl_3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::amk_grf>' -2 ${dat}/m4x4.grf | '$<TARGET_FILE:SCOTCH::acpl>' | '$<TARGET_FILE:SCOTCH::atst>'")

  # check_prog_amk

  add_test(NAME amk_ccc COMMAND $<TARGET_FILE:SCOTCH::amk_ccc> 5 ${dev_null})

  add_test(NAME amk_fft2 COMMAND $<TARGET_FILE:SCOTCH::amk_fft2> 5 ${dev_null})

  add_test(NAME amk_hy COMMAND $<TARGET_FILE:SCOTCH::amk_hy> 5 ${dev_null})

  add_test(NAME amk_m2 COMMAND $<TARGET_FILE:SCOTCH::amk_m2> 5 12 ${dev_null})

  add_test(NAME amk_m2_mo COMMAND $<TARGET_FILE:SCOTCH::amk_m2> -mo 5 12 ${dev_null})

  add_test(NAME amk_p2 COMMAND $<TARGET_FILE:SCOTCH::amk_p2> 5 7 ${dev_null})

  # check_prog_amk_grf

  add_test(NAME amk_grf_m16x16 COMMAND $<TARGET_FILE:SCOTCH::amk_grf> ${dat}/m16x16.grf ${dev_null})

  add_test(NAME amk_grf_m16x16_2 COMMAND $<TARGET_FILE:SCOTCH::amk_grf> -2 ${dat}/m16x16.grf ${dev_null})

  add_test(NAME amk_grf_m4x4 COMMAND $<TARGET_FILE:SCOTCH::amk_grf> -l${dat}/m4x4_vertlist.txt ${dat}/m4x4.grf ${dev_null})

  add_test(NAME amk_grf_m4x4_2 COMMAND $<TARGET_FILE:SCOTCH::amk_grf> -l${dat}/m4x4_vertlist.txt -2 ${dat}/m4x4.grf ${dev_null})

  # check_prog_atst

  add_test(NAME atst_4x4x4 COMMAND $<TARGET_FILE:SCOTCH::atst> ${tgt}/t4x4x4.tgt)

  # check_prog_gbase

  add_test(NAME test_gbase COMMAND ${BASH} -c
    "'$<TARGET_FILE:SCOTCH::gbase>' 1 '${dat}/m4x4.grf' m4x4_b1.grf && \
     '${CMAKE_COMMAND}' -E compare_files '${dat}/m4x4_b1.grf' m4x4_b1.grf && \
     '$<TARGET_FILE:SCOTCH::gbase>' 1 '${dat}/m4x4_b1.grf' m4x4_b1.grf && \
     '${CMAKE_COMMAND}' -E compare_files '${dat}/m4x4_b1.grf' m4x4_b1.grf && \
     '$<TARGET_FILE:SCOTCH::gbase>' 0 '${dat}/m4x4_b1.grf' m4x4.grf && \
     '${CMAKE_COMMAND}' -E compare_files '${dat}/m4x4.grf' m4x4.grf")

  # check_prog_gmk

  add_test(NAME gmk_hy COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_hy>' 5 | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_m2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_m2>' 5 1 | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_m2_b1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_m2>' -b1 5 4 -g${dev_null} | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_m2_t COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_m2>' -t 5 4 | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_m2_b1_t COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_m2>' -b1 -t 5 1 | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_m3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_m3>' -b1 5 4 3 -g${dev_null} | '$<TARGET_FILE:SCOTCH::gtst>'")

  add_test(NAME gmk_ub2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_ub2>' 5 | '$<TARGET_FILE:SCOTCH::gtst>'")

  # check_prog_mmk

  add_test(NAME mmk_m2_5_1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mmk_m2>' 5 1 m2_5_1.msh && '$<TARGET_FILE:SCOTCH::mtst>' m2_5_1.msh")

  add_test(NAME mmk_m2_5_4 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mmk_m2>' 5 4 m2_5_4.msh && '$<TARGET_FILE:SCOTCH::mtst>' m2_5_4.msh")

  add_test(NAME mmk_m3_5_4_3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mmk_m3>' 5 4 3 m3_5_4_3.msh && '$<TARGET_FILE:SCOTCH::mtst>' m3_5_4_3.msh")

  set_tests_properties(mmk_m2_5_1 mmk_m2_5_4 mmk_m3_5_4_3 PROPERTIES FIXTURES_SETUP MMK_MESHES)

  # check_prog_gmk_msh

  foreach(mmk_msh m2_5_1 m2_5_4 m3_5_4_3)
    add_test(NAME gmk_msh_${mmk_msh} COMMAND ${BASH} -c
      "'$<TARGET_FILE:SCOTCH::gmk_msh>' ${mmk_msh}.msh ${mmk_msh}.grf && '$<TARGET_FILE:SCOTCH::gtst>' ${mmk_msh}.grf")
    set_tests_properties(gmk_msh_${mmk_msh} PROPERTIES FIXTURES_REQUIRED MMK_MESHES FIXTURES_SETUP GMK_GRAPHS)
  endforeach()

  add_test(NAME gmk_msh_ship001 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' ${dat}/ship001.msh ${CMAKE_CURRENT_BINARY_DIR}/ship001.grf && '$<TARGET_FILE:SCOTCH::gtst>' ${CMAKE_CURRENT_BINARY_DIR}/ship001.grf")
  set_tests_properties(gmk_msh_ship001 PROPERTIES FIXTURES_SETUP GMK_GRAPHS)

  foreach(i RANGE 1 2)
    add_test(NAME gmk_msh_dual_${i} COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_d${i}.grf -d${i} && \
    '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_d${i}.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_d${i}.grf")
    set_tests_properties(gmk_msh_dual_${i} PROPERTIES FIXTURES_SETUP GMK_GRAPHS)
  endforeach()

  add_test(NAME gmk_msh_dual_3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_d3.grf -d3 && \
  '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_d2.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_d3.grf")
  set_tests_properties(gmk_msh_dual_3 PROPERTIES FIXTURES_SETUP GMK_GRAPHS)

  add_test(NAME gmk_msh_label COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_l.grf -l && \
    '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_l.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_l.grf")

  add_test(NAME gmk_msh_dual_label COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_d1_l.grf -d1 -l && \
    '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_d1_l.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_d1_l.grf")

  add_test(NAME gmk_msh_mesh_label COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2_lw.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_lw.grf && \
    '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_lw.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_lw.grf")

  add_test(NAME gmk_msh_dual_mesh_label COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gmk_msh>' '${dat}/small2_lw.msh' ${CMAKE_CURRENT_BINARY_DIR}/small2_lw_d1.grf -d1 -l && \
    '${CMAKE_COMMAND}' -E compare_files '${dat}/small2_lw_d1.grf' ${CMAKE_CURRENT_BINARY_DIR}/small2_lw_d1.grf")

  add_test(NAME gmk_msh_label_gout COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mmk_m2>' 5 4 -g${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_g.xyz ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_g.msh && \
    '$<TARGET_FILE:SCOTCH::gmk_msh>' ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_g.msh ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_l.grf -l && \
    '$<TARGET_FILE:SCOTCH::gout>' -oi -mn ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_l.grf ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_g.xyz - ${CMAKE_CURRENT_BINARY_DIR}/m2_5_4_l.iv")

  # check_prog_mcv

  foreach(mmk_msh m2_5_1 m2_5_4 m3_5_4_3)
    add_test(NAME mcv_msh_${mmk_msh} COMMAND ${BASH} -c
      "'$<TARGET_FILE:SCOTCH::mcv>' ${mmk_msh}.msh output_${mmk_msh}.msh -is -os && \
      '${CMAKE_COMMAND}' -E compare_files ${mmk_msh}.msh output_${mmk_msh}.msh")
    set_tests_properties(mcv_msh_${mmk_msh} PROPERTIES FIXTURES_REQUIRED MMK_MESHES)
  endforeach()

  # check_prog_mord

  foreach(mmk_msh m2_5_1 m2_5_4 m3_5_4_3)
    add_test(NAME mord_${mmk_msh} COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mord>' ${mmk_msh}.msh | '$<TARGET_FILE:SCOTCH::gotst>' ${mmk_msh}.grf")
    set_tests_properties(mord_${mmk_msh} PROPERTIES FIXTURES_REQUIRED MMK_MESHES)
  endforeach()

  add_test(NAME mord_ship001 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::mord>' ${dat}/ship001.msh -t${CMAKE_CURRENT_BINARY_DIR}/ship001.tre | '$<TARGET_FILE:SCOTCH::gotst>' ${CMAKE_CURRENT_BINARY_DIR}/ship001.grf")
  set_tests_properties(mord_ship001 PROPERTIES FIXTURES_REQUIRED GMK_GRAPHS)

  # check_prog_gmap

  add_test(NAME gmap_bump_h3 COMMAND $<TARGET_FILE:SCOTCH::gmap> ${dat}/bump.grf ${tgt}/h3.tgt bump_h3.map -vmt)

  add_test(NAME gmap_bump_sdm2d COMMAND $<TARGET_FILE:SCOTCH::gmap> ${dat}/bump.grf ${dat}/sub_dist_mesh2d.tgt bump_sdm2d.map -vmt)

  add_test(NAME gmap_small COMMAND $<TARGET_FILE:SCOTCH::gmap> ${dat}/small1.grf ${tgt}/m11x13.tgt small1_m11x13.map -vmt)

  # check_prog_gord

  add_test(NAME gord_bump COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/bump.grf ${CMAKE_CURRENT_BINARY_DIR}/bump.ord -t${CMAKE_CURRENT_BINARY_DIR}/bump.tre -Cu -vt)

  add_test(NAME gord_bump_b1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gord>' '${dat}/bump_b1.grf' '-On{sep=(/((vert)>(240))?(e{strat=g}|g|h);),ole=d{cmin=15,cmax=100000,frat=0},ose=g{pass=3}}' ${CMAKE_CURRENT_BINARY_DIR}/bump_b1.ord -Cr -vt")

  add_test(NAME gord_bump_b100000 COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/bump_b100000.grf ${CMAKE_CURRENT_BINARY_DIR}/bump_b100000.ord -Cd -vt)

  add_test(NAME gord_bump_imbal COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/bump_imbal_32.grf ${CMAKE_CURRENT_BINARY_DIR}/bump_imbal_32.ord -vt)

  add_test(NAME gord_compress-coarsen COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/compress-coarsen.grf ${CMAKE_CURRENT_BINARY_DIR}/compress-coarsen.ord -vt)

  add_test(NAME gord_disconnected COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/disconnected.grf ${CMAKE_CURRENT_BINARY_DIR}/disconnected.ord -cd -vt)

  add_test(NAME gord_m16x16_b100000_v COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gord>' '${dat}/m16x16_b100000_v.grf' '-On{sep=(/((vert)>(20))?h;),ole=b{cmin=100},ose=b{cmin=3}}' ${CMAKE_CURRENT_BINARY_DIR}/m16x16_b100000_v.ord -vt")

  add_test(NAME gord_nocoarsen COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/nocoarsen.grf ${CMAKE_CURRENT_BINARY_DIR}/nocoarsen.ord -vt)

  add_test(NAME gord_ship001 COMMAND $<TARGET_FILE:SCOTCH::gord> ${CMAKE_CURRENT_BINARY_DIR}/ship001.grf ${CMAKE_CURRENT_BINARY_DIR}/ship001.ord -vt)

  set_tests_properties(gord_bump gord_bump_b1 gord_bump_b100000 gord_bump_imbal gord_disconnected gord_m16x16_b100000_v gord_nocoarsen gord_compress-coarsen gord_ship001 PROPERTIES FIXTURES_SETUP GORD_DEPS)
  set_tests_properties(gord_ship001 PROPERTIES FIXTURES_REQUIRED GMK_GRAPHS)

  # check_prog_gotst

  foreach(grf bump bump_b1 bump_imbal_32 nocoarsen compress-coarsen)
    add_test(NAME gotst_${grf} COMMAND $<TARGET_FILE:SCOTCH::gotst> ${dat}/${grf}.grf ${CMAKE_CURRENT_BINARY_DIR}/${grf}.ord)
    set_tests_properties(gotst_${grf} PROPERTIES FIXTURES_REQUIRED GORD_DEPS)
  endforeach()

  add_test(NAME gotst_ship001 COMMAND $<TARGET_FILE:SCOTCH::gotst> ${CMAKE_CURRENT_BINARY_DIR}/ship001.grf ${CMAKE_CURRENT_BINARY_DIR}/ship001.ord)
  set_tests_properties(gotst_ship001 PROPERTIES FIXTURES_REQUIRED GORD_DEPS)

  # check_prog_gord_block

  add_test(NAME gord_block_1 COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/m4x4_b1_ev.grf m4x4_b1.ord '-ob{cmin=3,strat=s}')

  add_test(NAME gord_block_2 COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/m4x4_b1_ev.grf m4x4_b1_ev.ord '-ob{cmin=2,strat=s}')

  add_test(NAME gord_block_3 COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/m4x4_b1_ev.grf m4x4_b1_ev.ord '-ob{cmin=1,strat=s}')

  # check_prog_gpart

  add_test(NAME gpart_1 COMMAND $<TARGET_FILE:SCOTCH::gpart> 9 ${dat}/bump.grf ${CMAKE_CURRENT_BINARY_DIR}/bump_k9.map -Cd -vmt)

  add_test(NAME gpart_2 COMMAND $<TARGET_FILE:SCOTCH::gpart> 9 ${dat}/bump_b100000.grf ${CMAKE_CURRENT_BINARY_DIR}/bump_k9_b100000.map -Cu -vmt)

  add_test(NAME gpart_3 COMMAND $<TARGET_FILE:SCOTCH::gpart> 9 ${dat}/nocoarsen.grf ${CMAKE_CURRENT_BINARY_DIR}/nocoarsen_k9.map -Cr -vmt)

  add_test(NAME gpart_4 COMMAND $<TARGET_FILE:SCOTCH::gpart> 5 ${dat}/bump_b100000.grf bump_k5.map -Cf -vmt "-Mr{bal=0.05,sep=m{vert=120,low=(h{pass=10}|a)f{bal=0.05,move=120},asc=b{bnd=f{bal=0.05,move=120},org=f{bal=0.05,move=120}}}}|m{vert=1000,low=r{bal=0.05,sep=m{vert=120,low=(h{pass=10}|a)f{bal=0.05,move=120},asc=b{bnd=f{bal=0.05,move=120},org=f{bal=0.05,move=120}}}},asc=b{bnd=f{bal=0.05,move=120},org=f{bal=0.05,move=120}}}")

  add_test(NAME gpart_connected_1 COMMAND $<TARGET_FILE:SCOTCH::gpart> 9 ${dat}/compress-coarsen.grf compress-coarsen_k9_cc.map -cc -vmt)

  add_test(NAME gpart_connected_2 COMMAND $<TARGET_FILE:SCOTCH::gpart> 9 ${dat}/bump.grf bump_k9_cbc.map -cbc -vmt)

  set_tests_properties(gpart_1 gpart_2 gpart_3 gpart_4 PROPERTIES FIXTURES_SETUP GPART_DEPS)

  # check_prog_gout

  add_test(NAME gout_1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Oi{c,r}' '${dat}/bump.grf' '${dat}/bump.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9.map bump_k9.iv")
  set_tests_properties(gout_1 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Oi{g,r}' '${dat}/bump_b100000.grf' '${dat}/bump_b100000.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9_b100000.map bump_k9_b100000.iv")
  set_tests_properties(gout_2 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Om{e}' -gn '${dat}/bump.grf' ${dev_null} ${CMAKE_CURRENT_BINARY_DIR}/bump.ord bump_ord.eps")
  set_tests_properties(gout_3 PROPERTIES FIXTURES_REQUIRED GORD_DEPS)

  add_test(NAME gout_4 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Om{e}' -gn '${dat}/bump_b100000.grf' ${dev_null} ${CMAKE_CURRENT_BINARY_DIR}/bump_b100000.ord bump_ord_b100000.eps")
  set_tests_properties(gout_4 PROPERTIES FIXTURES_REQUIRED GORD_DEPS)

  add_test(NAME gout_om_identity COMMAND ${BASH} -c "awk 'NR == 1 { print; next } { print $1 \"\\t\" $1 }' ${CMAKE_CURRENT_BINARY_DIR}/bump_b100000.ord > bump_b100000_id.ord && \
  '$<TARGET_FILE:SCOTCH::gout>' '-Om{e}' -gn '${dat}/bump_b100000.grf' ${dev_null} bump_b100000_id.ord bump_ord_b100000_id.eps && \
  '$<TARGET_FILE:SCOTCH::gout>' '-Om{e}' -gn -mn '${dat}/bump_b100000.grf' ${dev_null} ${dev_null} bump_ord_b100000_mn.eps && \
  grep -v -e CreationDate -e Title bump_ord_b100000_id.eps > bump_ord_b100000_id.cmp && \
  grep -v -e CreationDate -e Title bump_ord_b100000_mn.eps > bump_ord_b100000_mn.cmp && \
  '${CMAKE_COMMAND}' -E compare_files bump_ord_b100000_id.cmp bump_ord_b100000_mn.cmp")
  set_tests_properties(gout_om_identity PROPERTIES FIXTURES_REQUIRED GORD_DEPS)

  add_test(NAME gout_om_duplicate COMMAND ${BASH} -c "awk 'NR == 3 { $2 = prev } { prev = $2; print }' ${CMAKE_CURRENT_BINARY_DIR}/bump.ord > bump_dup.ord && \
  ! '$<TARGET_FILE:SCOTCH::gout>' '-Om{e}' -gn '${dat}/bump.grf' ${dev_null} bump_dup.ord bump_ord_dup.eps")
  set_tests_properties(gout_om_duplicate PROPERTIES FIXTURES_REQUIRED GORD_DEPS)

  add_test(NAME gout_5 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Op{d,e,g,r,s}' '${dat}/bump.grf' '${dat}/bump.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9.map bump_k9.eps")
  set_tests_properties(gout_5 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_6 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Op{a,e,c,d,l}' '${dat}/bump_b100000.grf' '${dat}/bump_b100000.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9_b100000.map bump_k9_b100000.eps")
  set_tests_properties(gout_6 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_7 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Ot{c,d,v}' -mn '${dat}/bump.grf' '${dat}/bump.xyz' ${dev_null} bump_k9.tlp")
  set_tests_properties(gout_7 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_8 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Ot{b,a,r}' '${dat}/bump_b100000.grf' '${dat}/bump_b100000.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9_b100000.map bump_k9_b100000.tlp")
  set_tests_properties(gout_8 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_9 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Ov{r}' '${dat}/bump.grf' '${dat}/bump.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9.map bump_k9.vtk")
  set_tests_properties(gout_9 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  add_test(NAME gout_10 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gout>' '-Ov{v}' '${dat}/bump_b100000.grf' '${dat}/bump_b100000.xyz' ${CMAKE_CURRENT_BINARY_DIR}/bump_k9_b100000.map bump_k9_b100000.vtk")
  set_tests_properties(gout_10 PROPERTIES FIXTURES_REQUIRED GPART_DEPS)

  # check_prog_gpart_clustering

  add_test(NAME gpart_cluster_1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -q 1 '${dat}/bump.grf' bump_part_cls_9.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gpart>' -q 1 '${dat}/bump_b100000.grf' bump_b100000_part_cls_9.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gmtst>' '${dat}/bump_b100000.grf' '${tgt}/vcmplt.tgt' bump_b100000_part_cls_9.map")

  add_test(NAME gpart_cluster_2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -q 1 '${dat}/bump_imbal_32.grf' bump_imbal_32_part_cls_32.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gmtst>' '${dat}/bump_imbal_32.grf' '${tgt}/vhcub.tgt' bump_imbal_32_part_cls_32.map")

  # check_prog_gpart_overlap

  add_test(NAME gpart_overlap_1 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -o 9 '${dat}/bump.grf' bump_part_ovl_9.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gpart>' -o 9 '${dat}/bump_b100000.grf' bump_b100000_part_ovl_9.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gmtst>' -o '${dat}/bump_b100000.grf' '${tgt}/k9.tgt' bump_b100000_part_ovl_9.map")

  add_test(NAME gpart_overlap_2 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -o 32 '${dat}/bump_imbal_32.grf' bump_imbal_32_part_ovl_32.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gmtst>' -o '${dat}/bump_imbal_32.grf' '${tgt}/k32.tgt' bump_imbal_32_part_ovl_32.map")

  add_test(NAME gpart_overlap_3 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -o 6 '${dat}/bump_imbal_32.grf' bump_imbal_32_part_ovl_32_6.map '-me{strat=m{asc=b{width=3,bnd=d{pass=40,dif=1,rem=0}f{move=80,pass=-1,bal=0.01},org=f{move=80,pass=-1,bal=0.01}},low=r{job=t,bal=0.01,map=t,poli=S,sep=(m{asc=b{bnd=f{move=120,pass=-1,bal=0.01,type=b},org=f{move=120,pass=-1,bal=0.01,type=b},width=3},low=h{pass=10}f{move=120,pass=-1,bal=0.01,type=b},vert=120,rat=0.8}|m{asc=b{bnd=f{move=120,pass=-1,bal=0.01,type=b},org=f{move=120,pass=-1,bal=0.01,type=b},width=3},low=h{pass=10}f{move=120,pass=-1,bal=0.01,type=b},vert=120,rat=0.8})},vert=10000,rat=0.8,type=h}}f' -vmt")

  add_test(NAME gpart_overlap_4 COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gpart>' -o 24 '${dat}/m4x4.grf' bump_m4x4_part_ovl_24.map -vmt && \
    '$<TARGET_FILE:SCOTCH::gmtst>' -o '${dat}/m4x4.grf' '${tgt}/k24.tgt' bump_m4x4_part_ovl_24.map")

  # check_prog_gpart_remap

  add_test(NAME gpart_remap COMMAND $<TARGET_FILE:SCOTCH::gpart> 32 ${dat}/bump_imbal_32.grf ${dev_null} -ro${dat}/bump_old.map -vmt)

  # check_prog_gscat

  add_test(NAME gscat_1 COMMAND $<TARGET_FILE:SCOTCH::gscat> 4 ${dat}/small1.grf small1-%r.grf)

  add_test(NAME gscat_2 COMMAND $<TARGET_FILE:SCOTCH::gscat> 4 -i1 ${dat}/bump.grf bump4-%r.grf)

  # check_prog_gtst

  add_test(NAME gtst COMMAND ${BASH} -c "'$<TARGET_FILE:SCOTCH::gtst>' '${dat}/m4x4_b1_ev.grf' gtst_ev.txt && \
    '$<TARGET_FILE:SCOTCH::gtst>' '${dat}/m4x4_b1_elv.grf' gtst_elv.txt && \
    '${CMAKE_COMMAND}' -E compare_files gtst_ev.txt gtst_elv.txt")

  # check_prog_full

  add_test(NAME prg_full_1 COMMAND $<TARGET_FILE:SCOTCH::gord> ${dat}/bump.grf bump_f.ord -vt)

  add_test(NAME prg_full_2 COMMAND $<TARGET_FILE:SCOTCH::gpart> 3 ${dat}/bump.grf bump_f.map -vt)

  add_test(NAME prg_full_3 COMMAND $<TARGET_FILE:SCOTCH::gpart> -o 3 ${dat}/bump.grf bump_fo.map -vt)
endif(SCOTCH_BUILD_EXECUTABLES)

####################################
#  Tests of the parallel programs  #
####################################

if(BUILD_PTSCOTCH AND SCOTCH_BUILD_EXECUTABLES)
  # check_prog_dgord
  add_test(NAME dgord_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgord> ${dat}/bump.grf ${dev_null} -vt)

  add_test(NAME dgord_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgord> ${dat}/bump_b100000.grf ${dev_null} -vt)

  add_test(NAME dgord_3 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:SCOTCH::dgord> ${dat}/small1-%r.grf small1.ord -vt)

  # check_prog_dgmap

  add_test(NAME dgmap_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgmap> ${dat}/bump.grf ${tgt}/k32.tgt ${dev_null} -vmt)

  add_test(NAME dgmap_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgmap> ${dat}/bump.grf %-${tgt}/k32.tgt ${dev_null} -vmt)

  # check_prog_dgpart

  add_test(NAME dgpart_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgpart> 9 ${dat}/bump.grf ${dev_null} -Cu -vmt)

  add_test(NAME dgpart_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgpart> 9 ${dat}/bump_b100000.grf ${dev_null} -Cd -vmt)

  add_test(NAME dgpart_3 COMMAND ${BASH} -c "'${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 4 '$<TARGET_FILE:SCOTCH::dgpart>' 50 '${dat}/small1-%r.grf' ${dev_null} -vmt")

  add_test(NAME dgpart_connected_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgpart> 9 ${dat}/compress-coarsen.grf compress-coarsen_k9_dcc.map -cc -vmt)

  add_test(NAME dgpart_connected_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 3 $<TARGET_FILE:SCOTCH::dgpart> 9 ${dat}/bump.grf bump_k9_dcbc.map -cbc -vmt)

  # check_prog_dgscat-dggath

  add_test(NAME test_dgscat COMMAND
    ${BASH} -c "rm -f out_dgscat-*.grf out_dggat.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dgscat>' \
      -r1 -c '${dat}/m16x16.grf' out_dgscat-%r.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dggath>' \
      -r1 -c out_dgscat-%r.grf out_dggat.grf && \
      '${CMAKE_COMMAND}' -E compare_files '${dat}/m16x16.grf' out_dggat.grf")

  add_test(NAME test_dgscat_b100000 COMMAND
    ${BASH} -c "rm -f out_b100000_dgscat-*.grf out_b100000_ddgat.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dgscat>' \
      -c '${dat}/m16x16_b100000.grf' out_b100000_dgscat-%r.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dggath>' \
      -c out_b100000_dgscat-%r.grf out_b100000_ddgat.grf && \
      '${CMAKE_COMMAND}' -E compare_files '${dat}/m16x16_b100000.grf' out_b100000_ddgat.grf")

  add_test(NAME test_dgscat_b1 COMMAND
    ${BASH} -c "rm -f out_m1elv_dgscat-*.grf out_m1elv_ddgat.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dgscat>' \
      -c '${dat}/m4x4_b1_elv.grf' out_m1elv_dgscat-%r.grf && \
      '${MPIEXEC_EXECUTABLE}' ${MPIEXEC_PREFLAGS_STR} ${MPIEXEC_NUMPROC_FLAG} 3 '$<TARGET_FILE:SCOTCH::dggath>' \
      -c out_m1elv_dgscat-%r.grf out_m1elv_ddgat.grf && \
      '${CMAKE_COMMAND}' -E compare_files '${dat}/m4x4_b1_elv.grf' out_m1elv_ddgat.grf")

  # check_prog_dgtst

  add_test(NAME dgtst COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:SCOTCH::dgtst> ${dat}/small1-%r.grf)

  # check_prog_dfull

  add_test(NAME dfull_1 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:SCOTCH::dgord> ${dat}/bump.grf bump_df.ord -vt)

  add_test(NAME dfull_2 COMMAND ${MPIEXEC_EXECUTABLE} ${MPIEXEC_PREFLAGS} ${MPIEXEC_NUMPROC_FLAG} 4 $<TARGET_FILE:SCOTCH::dgpart> 3 ${dat}/bump.grf bump_df.map -vmt)
endif(BUILD_PTSCOTCH AND SCOTCH_BUILD_EXECUTABLES)
