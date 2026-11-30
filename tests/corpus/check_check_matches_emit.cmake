# Requires `zlang check` and `zlang --emit-c` to agree on every corpus entry: both accept the same
# programs and both reject the same programs. Check runs the emitter and discards the output, so a
# divergence means an emitter-only rejection the front end does not see.

cmake_policy(SET CMP0012 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED SOURCE_ROOT OR NOT DEFINED MANIFEST
   OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR
            "check_check_matches_emit requires ZLANG_COMPILE, SOURCE_ROOT, MANIFEST, WORK_DIR")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/materialize.cmake")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(STRINGS "${MANIFEST}" _entries)

set(_checked 0)
set(_failures "")
foreach(_entry IN LISTS _entries)
    if(_entry MATCHES "^#" OR _entry STREQUAL "")
        continue()
    endif()
    string(FIND "${_entry}" "|" _separator)
    string(SUBSTRING "${_entry}" 0 ${_separator} _target)
    math(EXPR _after "${_separator} + 1")
    string(SUBSTRING "${_entry}" ${_after} -1 _expect)
    if(_expect STREQUAL "invalid")
        continue()
    endif()
    corpus_materialize("${_target}" "${WORK_DIR}/work")

    execute_process(COMMAND "${ZLANG_COMPILE}" check ${CORPUS_SOURCE}
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _check
                    OUTPUT_QUIET ERROR_VARIABLE _check_error)
    execute_process(COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _emit
                    OUTPUT_QUIET ERROR_VARIABLE _emit_error)

    set(_check_ok FALSE)
    if(_check EQUAL 0)
        set(_check_ok TRUE)
    endif()
    set(_emit_ok FALSE)
    if(_emit EQUAL 0)
        set(_emit_ok TRUE)
    endif()
    if(NOT _check_ok STREQUAL _emit_ok)
        string(APPEND _failures
               "${_target}: check exited ${_check}, --emit-c exited ${_emit}\n" "${_check_error}"
               "${_emit_error}\n")
    else()
        math(EXPR _checked "${_checked} + 1")
    endif()
    file(REMOVE "${WORK_DIR}/work/case.c")
endforeach()

if(NOT _failures STREQUAL "")
    message(FATAL_ERROR "check and --emit-c disagree:\n${_failures}")
endif()
if(_checked EQUAL 0)
    message(FATAL_ERROR "no entry compared check with --emit-c")
endif()
message(STATUS "check: ${_checked} entries accepted or rejected by check and --emit-c alike")
