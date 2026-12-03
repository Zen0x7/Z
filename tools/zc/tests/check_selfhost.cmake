if(NOT ZLANG_COMPILE OR NOT C_COMPILER OR NOT SOURCE_DIR OR NOT WORK_DIR)
    message(FATAL_ERROR "check_selfhost.cmake requires compiler, source and work dir")
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${SOURCE_DIR}/" DESTINATION "${WORK_DIR}")

set(_bootstrap_sources src/output.zlang src/lexer.zlang src/emit.zlang src/main.zlang)

function(zlang_selfhost_build executable sources extra_sources extra_flags)
    if(C_COMPILER_ID MATCHES "MSVC" OR C_COMPILER_FRONTEND STREQUAL "MSVC")
        execute_process(
            COMMAND "${C_COMPILER}" /nologo /W4 /WX /I. /Ibuild/include ${extra_flags} ${sources}
                    host/hostio.c ${extra_sources} /Fe"${executable}"
            WORKING_DIRECTORY "${WORK_DIR}"
            RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output
            ERROR_VARIABLE compile_error)
    else()
        execute_process(
            COMMAND "${C_COMPILER}" -std=c11 -Wall -Wextra -Werror -pedantic -I. -Ibuild/include
                    ${extra_flags} ${sources} host/hostio.c ${extra_sources} -o "${executable}" -lm
            WORKING_DIRECTORY "${WORK_DIR}"
            RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output
            ERROR_VARIABLE compile_error)
    endif()
    if(NOT compile_result EQUAL 0)
        message(FATAL_ERROR "selfhost compile failed: ${compile_error}${compile_output}")
    endif()
endfunction()

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "ZLANG_CC=${C_COMPILER}" "${ZLANG_COMPILE}" src/main.zlang
            --emit-c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE bootstrap_result OUTPUT_VARIABLE bootstrap_output ERROR_VARIABLE bootstrap_error)
if(NOT bootstrap_result EQUAL 0)
    message(FATAL_ERROR "selfhost bootstrap failed: ${bootstrap_error}${bootstrap_output}")
endif()

zlang_selfhost_build("${WORK_DIR}/bin/zlang_selfhost" "build/selfhost.c" "host/main.c" "")

execute_process(
    COMMAND "${WORK_DIR}/bin/zlang_selfhost" ${_bootstrap_sources}
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE stage1_result OUTPUT_VARIABLE stage1_text ERROR_VARIABLE stage1_error)
if(NOT stage1_result EQUAL 0)
    message(FATAL_ERROR "selfhost stage1 emit failed: ${stage1_error}")
endif()
file(WRITE "${WORK_DIR}/build/stage1.c" "${stage1_text}")

zlang_selfhost_build("${WORK_DIR}/bin/zlang_stage1" "build/stage1.c" "host/main.c"
                     "-DZLANG_SELFHOST_ENTRY=compile_all")

execute_process(
    COMMAND "${WORK_DIR}/bin/zlang_stage1" ${_bootstrap_sources}
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE stage2_result OUTPUT_VARIABLE stage2_text ERROR_VARIABLE stage2_error)
if(NOT stage2_result EQUAL 0)
    message(FATAL_ERROR "selfhost stage2 emit failed: ${stage2_error}")
endif()

if(NOT stage1_text STREQUAL stage2_text)
    message(FATAL_ERROR "selfhost fixed point failed: stage1 and stage2 differ")
endif()

foreach(_name arithmetic arrays_loops strings structs modules)
    if(_name STREQUAL "modules")
        # SH2b: the bootstrap only concatenates its inputs, so dependency order matters.
        set(_fixture_sources "${WORK_DIR}/tests/math.zlang" "${WORK_DIR}/tests/modules_main.zlang")
        set(_fixture "${WORK_DIR}/tests/modules_main.zlang")
    else()
        set(_fixture_sources "${WORK_DIR}/tests/${_name}.zlang")
        set(_fixture "${WORK_DIR}/tests/${_name}.zlang")
    endif()
    set(_fixture_c "${WORK_DIR}/build/${_name}.c")
    set(_fixture_exe "${WORK_DIR}/bin/${_name}")

    execute_process(
        COMMAND "${WORK_DIR}/bin/zlang_stage1" ${_fixture_sources}
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE fixture_emit OUTPUT_VARIABLE fixture_text ERROR_VARIABLE fixture_error)
    if(NOT fixture_emit EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} emit failed: ${fixture_error}")
    endif()
    file(WRITE "${_fixture_c}" "${fixture_text}")
    zlang_selfhost_build("${_fixture_exe}" "${_fixture_c}" "" "")

    execute_process(
        COMMAND "${_fixture_exe}"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE fixture_run OUTPUT_VARIABLE actual_output ERROR_VARIABLE fixture_run_error)
    if(NOT fixture_run EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} run failed: ${fixture_run_error}")
    endif()
    file(READ "${WORK_DIR}/golden/${_name}.expected" expected_output)
    if(NOT actual_output STREQUAL expected_output)
        message(FATAL_ERROR "selfhost fixture ${_name} mismatch: '${actual_output}'")
    endif()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "ZLANG_CC=${C_COMPILER}" "${ZLANG_COMPILE}" "${_fixture}"
                --emit-c
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE reference_result OUTPUT_VARIABLE reference_output
        ERROR_VARIABLE reference_error)
    if(NOT reference_result EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} is not valid Zlang: ${reference_error}")
    endif()
endforeach()


set(_unsupported_fixture "${WORK_DIR}/tests/unsupported_heap.zlang")
execute_process(
    COMMAND "${WORK_DIR}/bin/zlang_stage1" "${_unsupported_fixture}"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE unsupported_result OUTPUT_VARIABLE unsupported_text
    ERROR_VARIABLE unsupported_error)
if(unsupported_result EQUAL 0)
    message(FATAL_ERROR "selfhost silently accepted heap ownership")
endif()
file(READ "${WORK_DIR}/golden/unsupported_heap.expected" expected_unsupported)
string(STRIP "${expected_unsupported}" expected_unsupported)
string(FIND "${unsupported_error}" "${expected_unsupported}" unsupported_position)
if(unsupported_position LESS 0)
    message(FATAL_ERROR "selfhost unsupported diagnostic mismatch: '${unsupported_error}'")
endif()
string(FIND "${unsupported_text}" "app_local_owner" heap_position)
if(heap_position GREATER -1)
    message(FATAL_ERROR "selfhost emitted C for a heap handle it cannot translate")
endif()

set(_error_fixture "${WORK_DIR}/tests/error_string.zlang")
execute_process(
    COMMAND "${WORK_DIR}/bin/zlang_stage1" "${_error_fixture}"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE error_result OUTPUT_QUIET ERROR_VARIABLE error_text)
if(error_result EQUAL 0)
    message(FATAL_ERROR "selfhost accepted an unterminated string literal")
endif()
file(READ "${WORK_DIR}/golden/error_string.expected" expected_error)
string(STRIP "${expected_error}" expected_error)
string(FIND "${error_text}" "${expected_error}" error_position)
if(error_position LESS 0)
    message(FATAL_ERROR "selfhost diagnostic mismatch: '${error_text}'")
endif()
string(FIND "${error_text}" "error_string.zlang:4:" error_location)
if(error_location LESS 0)
    message(FATAL_ERROR "selfhost diagnostic has no location: '${error_text}'")
endif()
