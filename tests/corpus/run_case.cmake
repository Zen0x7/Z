# Runs one corpus entry and checks the outcome against its expectation.
#
# Required: ZLANG_COMPILE, SOURCE_ROOT, TARGET, EXPECT, WORK_DIR
#
# Expectations: ok, library, diag:<code>, invalid. A ZLANG1000 diagnostic always fails the case: it
# means the compiler gave up without describing the input.

cmake_policy(SET CMP0012 NEW)
cmake_policy(SET CMP0130 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED SOURCE_ROOT OR NOT DEFINED TARGET OR NOT DEFINED EXPECT
   OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR "run_case requires ZLANG_COMPILE, SOURCE_ROOT, TARGET, EXPECT, WORK_DIR")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/materialize.cmake")
corpus_materialize("${TARGET}" "${WORK_DIR}")
file(REMOVE "${WORK_DIR}/case.c")

execute_process(
    COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr)
set(_combined "${_stdout}${_stderr}")

if(_combined MATCHES "ZLANG1000")
    message(FATAL_ERROR "${TARGET}: internal compiler failure\n${_combined}")
endif()

if(EXPECT STREQUAL "ok")
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "${TARGET}: expected success, got ${_result}\n${_combined}")
    endif()
    if(NOT EXISTS "${WORK_DIR}/case.c")
        message(FATAL_ERROR "${TARGET}: no generated C at ${WORK_DIR}/case.c")
    endif()
elseif(EXPECT STREQUAL "library")
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "${TARGET}: expected a library unit, got ${_result}\n${_combined}")
    endif()
    if(NOT _combined MATCHES "no main function")
        message(FATAL_ERROR "${TARGET}: expected a library-unit note\n${_combined}")
    endif()
elseif(EXPECT MATCHES "^diag:")
    string(SUBSTRING "${EXPECT}" 5 -1 _code)
    if(_result EQUAL 0)
        message(FATAL_ERROR "${TARGET}: expected ZLANG${_code}, the driver succeeded")
    endif()
    if(NOT _combined MATCHES "error\\[ZLANG${_code}\\]")
        message(FATAL_ERROR "${TARGET}: expected ZLANG${_code}\n${_combined}")
    endif()
elseif(EXPECT STREQUAL "invalid")
    if(_result EQUAL 0)
        message(FATAL_ERROR "${TARGET}: expected a rejection, the driver succeeded")
    endif()
    if(_combined STREQUAL "")
        message(FATAL_ERROR "${TARGET}: rejected without a diagnostic")
    endif()
else()
    message(FATAL_ERROR "unknown expectation: ${EXPECT}")
endif()
