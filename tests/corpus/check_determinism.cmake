# Emits every `ok` corpus entry twice and requires byte-identical C. A difference means the emitter
# carries state across runs.

cmake_policy(SET CMP0012 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED SOURCE_ROOT OR NOT DEFINED MANIFEST
   OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR "check_determinism requires ZLANG_COMPILE, SOURCE_ROOT, MANIFEST, WORK_DIR")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/materialize.cmake")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(STRINGS "${MANIFEST}" _entries)

set(_checked 0)
foreach(_entry IN LISTS _entries)
    if(_entry MATCHES "^#" OR _entry STREQUAL "")
        continue()
    endif()
    string(FIND "${_entry}" "|" _separator)
    string(SUBSTRING "${_entry}" 0 ${_separator} _target)
    math(EXPR _after "${_separator} + 1")
    string(SUBSTRING "${_entry}" ${_after} -1 _expect)
    if(NOT _expect STREQUAL "ok")
        continue()
    endif()
    math(EXPR _checked "${_checked} + 1")
    corpus_materialize("${_target}" "${WORK_DIR}/work")
    execute_process(COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _first OUTPUT_QUIET ERROR_VARIABLE _error)
    if(NOT _first EQUAL 0)
        message(FATAL_ERROR "${_target}: first emission failed\n${_error}")
    endif()
    file(READ "${WORK_DIR}/work/case.c" _first_text)
    file(REMOVE "${WORK_DIR}/work/case.c")
    execute_process(COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _second OUTPUT_QUIET ERROR_VARIABLE _error)
    if(NOT _second EQUAL 0)
        message(FATAL_ERROR "${_target}: second emission failed\n${_error}")
    endif()
    file(READ "${WORK_DIR}/work/case.c" _second_text)
    if(NOT _first_text STREQUAL _second_text)
        message(FATAL_ERROR "${_target}: two emissions of the same source differ")
    endif()
    file(REMOVE "${WORK_DIR}/work/case.c")
endforeach()

if(_checked EQUAL 0)
    message(FATAL_ERROR "determinism checked no entries")
endif()
message(STATUS "determinism: ${_checked} entries emitted identically twice")
