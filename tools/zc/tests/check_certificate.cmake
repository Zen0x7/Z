if(NOT ZLANG_COMPILE OR NOT ZLANG_VERIFY OR NOT SOURCE_DIR OR NOT WORK_DIR OR NOT C_COMPILER)
    message(FATAL_ERROR "check_certificate.cmake requires compiler, verifier, source and work dir")
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${SOURCE_DIR}/" DESTINATION "${WORK_DIR}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "ZLANG_CC=${C_COMPILER}" "${ZLANG_COMPILE}" main.zlang
            --emit-c --c-output build/main.c --certificate build/main.cert
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output ERROR_VARIABLE compile_error)
if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "certificate compile failed: ${compile_error}${compile_output}")
endif()

execute_process(
    COMMAND "${ZLANG_VERIFY}" --certificate build/main.cert --source main.zlang --c build/main.c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE verify_result OUTPUT_VARIABLE verify_output ERROR_VARIABLE verify_error)
if(NOT verify_result EQUAL 0)
    message(FATAL_ERROR "certificate verification failed: ${verify_error}${verify_output}")
endif()

file(READ "${WORK_DIR}/build/main.cert" certificate)
string(FIND "${certificate}" "\"schema\": 1" schema_position)
if(schema_position LESS 0)
    message(FATAL_ERROR "certificate has no schema version")
endif()

file(READ "${WORK_DIR}/main.zlang" original_source)
file(WRITE "${WORK_DIR}/tampered.zlang" "${original_source}\n")
execute_process(
    COMMAND "${ZLANG_VERIFY}" --certificate build/main.cert --source tampered.zlang --c build/main.c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE tamper_result OUTPUT_QUIET ERROR_QUIET)
if(tamper_result EQUAL 0)
    message(FATAL_ERROR "tampered source was accepted")
endif()

string(REPLACE "\"schema\": 1" "\"schema\": 9" bad_certificate "${certificate}")
file(WRITE "${WORK_DIR}/bad.cert" "${bad_certificate}")
execute_process(
    COMMAND "${ZLANG_VERIFY}" --certificate bad.cert --source main.zlang --c build/main.c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE malformed_result OUTPUT_QUIET ERROR_QUIET)
if(malformed_result EQUAL 0)
    message(FATAL_ERROR "malformed certificate was accepted")
endif()

# A certificate whose plan releases the same owner twice on one path must be rejected even when
# both hashes still match the unchanged source and C.
file(READ "${WORK_DIR}/build/main.cert" _plan)
string(FIND "${_plan}" "\"owner\": 0" _release_start)
if(_release_start LESS 0)
    message(FATAL_ERROR "certificate has no release to tamper with")
endif()
string(REGEX REPLACE "\"node\": ([0-9]+), \"terminal\": ([01])}"
       "\"node\": \\1, \"terminal\": \\2},\n    {\"owner\": 0, \"line\": 1, \"fallthrough\": 0, \"mask\": 0, \"block\": 1, \"value\": 1, \"node\": 1, \"terminal\": 0}"
       _double_plan "${_plan}")
file(WRITE "${WORK_DIR}/build/double.cert" "${_double_plan}")
execute_process(
    COMMAND "${ZLANG_VERIFY}" --certificate build/double.cert --source main.zlang
            --c build/main.c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE double_result OUTPUT_VARIABLE double_output ERROR_VARIABLE double_error)
if(double_result EQUAL 0)
    message(FATAL_ERROR "certificate with a duplicate release was accepted")
endif()
string(FIND "${double_error}${double_output}" "twice" _twice_position)
if(_twice_position LESS 0)
    message(FATAL_ERROR "duplicate release was rejected for the wrong reason: ${double_error}${double_output}")
endif()
