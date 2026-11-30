# Emits every `ok` corpus entry with a lifecycle certificate, verifies it, then corrupts the emitted
# C and requires the verifier to reject it.

cmake_policy(SET CMP0012 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED ZLANG_VERIFY OR NOT DEFINED SOURCE_ROOT
   OR NOT DEFINED MANIFEST OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR
            "check_certificates requires ZLANG_COMPILE, ZLANG_VERIFY, SOURCE_ROOT, MANIFEST, WORK_DIR")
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
    corpus_materialize("${_target}" "${WORK_DIR}/work")
    file(REMOVE "${WORK_DIR}/work/case.c")
    execute_process(COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
                            --certificate "${WORK_DIR}/work/case.cert"
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _emit OUTPUT_QUIET ERROR_VARIABLE _emit_error)
    if(NOT _emit EQUAL 0)
        message(FATAL_ERROR "${_target}: emission failed\n${_emit_error}")
    endif()
    if(NOT EXISTS "${WORK_DIR}/work/case.cert")
        message(FATAL_ERROR "${_target}: no certificate was written")
    endif()
    execute_process(COMMAND "${ZLANG_VERIFY}" --certificate "${WORK_DIR}/work/case.cert"
                            --source "${CORPUS_SOURCE}" --c "${WORK_DIR}/work/case.c"
                    RESULT_VARIABLE _verify
                    OUTPUT_VARIABLE _verify_output
                    ERROR_VARIABLE _verify_error)
    if(NOT _verify EQUAL 0)
        message(FATAL_ERROR "${_target}: certificate did not verify\n${_verify_output}${_verify_error}")
    endif()
    file(READ "${WORK_DIR}/work/case.c" _c_text)
    file(COPY "${WORK_DIR}/work/case.c" DESTINATION "${WORK_DIR}/work/original")
    string(APPEND _c_text "\n/* tampered */\n")
    file(WRITE "${WORK_DIR}/work/case.c" "${_c_text}")
    execute_process(COMMAND "${ZLANG_VERIFY}" --certificate "${WORK_DIR}/work/case.cert"
                            --source "${CORPUS_SOURCE}" --c "${WORK_DIR}/work/case.c"
                    RESULT_VARIABLE _tampered
                    OUTPUT_QUIET ERROR_QUIET)
    if(_tampered EQUAL 0)
        message(FATAL_ERROR "${_target}: tampered C still verified")
    endif()
    file(REMOVE "${WORK_DIR}/work/case.c" "${WORK_DIR}/work/case.cert")
    file(REMOVE_RECURSE "${WORK_DIR}/work/original")
    math(EXPR _checked "${_checked} + 1")
endforeach()

if(_checked EQUAL 0)
    message(FATAL_ERROR "no certificate was checked")
endif()
message(STATUS "certificates: ${_checked} verified, ${_checked} tampered copies rejected")
