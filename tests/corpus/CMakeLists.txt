# Corpus runner. One CTest case per manifest entry, plus cross-cutting invariant checks.
#
# The manifest is `cases.txt`: `<target>|<expectation>`. Regenerate it with
# `python3 tests/corpus/generate_cases.py` after a change that alters what the compiler accepts.

if(NOT ZLANG_BUILD_TESTS)
    return()
endif()

set(_manifest "${CMAKE_CURRENT_SOURCE_DIR}/cases.txt")
if(NOT EXISTS "${_manifest}")
    message(FATAL_ERROR "corpus manifest not found: ${_manifest}")
endif()

file(STRINGS "${_manifest}" _entries)
set(_count 0)
foreach(_entry IN LISTS _entries)
    if(_entry MATCHES "^#" OR _entry STREQUAL "")
        continue()
    endif()
    string(FIND "${_entry}" "|" _separator)
    if(_separator EQUAL -1)
        message(FATAL_ERROR "corpus entry has no expectation: ${_entry}")
    endif()
    string(SUBSTRING "${_entry}" 0 ${_separator} _target)
    math(EXPR _after "${_separator} + 1")
    string(SUBSTRING "${_entry}" ${_after} -1 _expect)
    string(REGEX REPLACE "[^A-Za-z0-9]+" "." _slug "${_target}")
    string(REGEX REPLACE "\\.+" "." _slug "${_slug}")
    string(REGEX REPLACE "\\.$" "" _slug "${_slug}")
    math(EXPR _count "${_count} + 1")
    add_test(NAME "zlang.corpus.${_slug}"
             COMMAND "${CMAKE_COMMAND}"
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
                     "-DTARGET=${_target}"
                     "-DEXPECT=${_expect}"
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/cases/${_slug}
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/run_case.cmake")
    set_tests_properties("zlang.corpus.${_slug}" PROPERTIES LABELS "module:corpus")
endforeach()

if(_count EQUAL 0)
    message(FATAL_ERROR "corpus manifest has no entries")
endif()
message(STATUS "zlang corpus: ${_count} entries")

# Invariants that cross the whole corpus.
add_test(NAME zlang.corpus.determinism
         COMMAND "${CMAKE_COMMAND}"
                 -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                 -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
                 -DMANIFEST=${_manifest}
                 -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/determinism
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_determinism.cmake")
set_tests_properties(zlang.corpus.determinism PROPERTIES LABELS "module:corpus")

add_test(NAME zlang.corpus.compiles_c
         COMMAND "${CMAKE_COMMAND}"
                 -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                 -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
                 -DMANIFEST=${_manifest}
                 -DC_COMPILER=${CMAKE_C_COMPILER}
                 -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/compiles_c
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_compiles_c.cmake")
set_tests_properties(zlang.corpus.compiles_c PROPERTIES LABELS "module:corpus")

add_test(NAME zlang.corpus.certificates
         COMMAND "${CMAKE_COMMAND}"
                 -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                 -DZLANG_VERIFY=$<TARGET_FILE:zlang_verify_driver>
                 -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
                 -DMANIFEST=${_manifest}
                 -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/certificates
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_certificates.cmake")
set_tests_properties(zlang.corpus.certificates PROPERTIES LABELS "module:corpus")

find_program(ZLANG_NODE_EXECUTABLE NAMES node)
if(ZLANG_NODE_EXECUTABLE)
    add_test(NAME zlang.corpus.wasm_differential
             COMMAND "${ZLANG_NODE_EXECUTABLE}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/check_wasm_differential.mjs"
                     "${_manifest}"
                     "${CMAKE_SOURCE_DIR}"
                     "$<TARGET_FILE:zlang_driver>"
                     "${CMAKE_SOURCE_DIR}/site/public/compiler")
    set_tests_properties(zlang.corpus.wasm_differential PROPERTIES
                         LABELS "module:corpus"
                         SKIP_RETURN_CODE 77)
else()
    message(WARNING "zlang corpus: node not found, the wasm differential check is skipped;"
                    " install node to compare the browser toolchain with the driver")
endif()

add_test(NAME zlang.corpus.check_matches_emit
         COMMAND "${CMAKE_COMMAND}"
                 -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                 -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
                 -DMANIFEST=${_manifest}
                 -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/check_matches_emit
                 -P "${CMAKE_CURRENT_SOURCE_DIR}/check_check_matches_emit.cmake")
set_tests_properties(zlang.corpus.check_matches_emit PROPERTIES LABELS "module:corpus")
