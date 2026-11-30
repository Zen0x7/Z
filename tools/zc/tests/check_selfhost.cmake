if(NOT ZLANG_COMPILE OR NOT C_COMPILER OR NOT SOURCE_DIR OR NOT WORK_DIR)
    message(FATAL_ERROR "check_selfhost.cmake requires compiler, source and work dir")
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${SOURCE_DIR}/" DESTINATION "${WORK_DIR}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "ZLANG_CC=${C_COMPILER}" "${ZLANG_COMPILE}" src/compiler.zlang
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE bootstrap_result OUTPUT_VARIABLE bootstrap_output ERROR_VARIABLE bootstrap_error)
if(NOT bootstrap_result EQUAL 0)
    message(FATAL_ERROR "selfhost bootstrap failed: ${bootstrap_error}${bootstrap_output}")
endif()

set(_stage1_c "${WORK_DIR}/build/stage1.c")
set(_stage2_c "${WORK_DIR}/build/stage2.c")
set(_stage1_exe "${WORK_DIR}/bin/zlang_stage1")

execute_process(
    COMMAND "${WORK_DIR}/bin/zlang_selfhost" INPUT_FILE "${WORK_DIR}/src/compiler.zlang"
            OUTPUT_FILE "${_stage1_c}"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE emit_result)
if(NOT emit_result EQUAL 0)
    message(FATAL_ERROR "selfhost stage1 emit failed")
endif()

if(C_COMPILER_ID MATCHES "MSVC" OR C_COMPILER_FRONTEND STREQUAL "MSVC")
    execute_process(
        COMMAND "${C_COMPILER}" /nologo /W4 /WX /I. /Ibuild/include "${_stage1_c}"
                host/hostio.c /Fe"${_stage1_exe}"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output ERROR_VARIABLE compile_error)
else()
    execute_process(
        COMMAND "${C_COMPILER}" -std=c11 -Wall -Wextra -Werror -pedantic -I. -Ibuild/include
                "${_stage1_c}" host/hostio.c -o "${_stage1_exe}" -lm
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output ERROR_VARIABLE compile_error)
endif()
if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "selfhost stage1 compile failed: ${compile_error}${compile_output}")
endif()

execute_process(
    COMMAND "${_stage1_exe}" INPUT_FILE "${WORK_DIR}/src/compiler.zlang"
            OUTPUT_FILE "${_stage2_c}"
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE stage2_result)
if(NOT stage2_result EQUAL 0)
    message(FATAL_ERROR "selfhost stage2 emit failed")
endif()
file(READ "${_stage1_c}" stage1_text)
file(READ "${_stage2_c}" stage2_text)
if(NOT stage1_text STREQUAL stage2_text)
    message(FATAL_ERROR "selfhost fixed point failed")
endif()

foreach(_name arithmetic arrays_loops strings)
    set(_fixture "${WORK_DIR}/tests/${_name}.zlang")
    set(_fixture_c "${WORK_DIR}/build/${_name}.c")
    set(_fixture_exe "${WORK_DIR}/bin/${_name}")
    set(_fixture_out "${WORK_DIR}/build/${_name}.out")
    execute_process(
        COMMAND "${_stage1_exe}" INPUT_FILE "${_fixture}" OUTPUT_FILE "${_fixture_c}"
        WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE fixture_emit)
    if(NOT fixture_emit EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} emit failed")
    endif()
    if(C_COMPILER_ID MATCHES "MSVC" OR C_COMPILER_FRONTEND STREQUAL "MSVC")
        execute_process(
            COMMAND "${C_COMPILER}" /nologo /W4 /WX /I. /Ibuild/include "${_fixture_c}"
                    host/hostio.c /Fe"${_fixture_exe}"
            WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE fixture_compile
            OUTPUT_VARIABLE fixture_output ERROR_VARIABLE fixture_error)
    else()
        execute_process(
            COMMAND "${C_COMPILER}" -std=c11 -Wall -Wextra -Werror -pedantic -I. -Ibuild/include
                    "${_fixture_c}" host/hostio.c -o "${_fixture_exe}" -lm
            WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE fixture_compile
            OUTPUT_VARIABLE fixture_output ERROR_VARIABLE fixture_error)
    endif()
    if(NOT fixture_compile EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} compile failed: ${fixture_error}${fixture_output}")
    endif()
    execute_process(
        COMMAND "${_fixture_exe}" OUTPUT_FILE "${_fixture_out}"
        WORKING_DIRECTORY "${WORK_DIR}" RESULT_VARIABLE fixture_run)
    if(NOT fixture_run EQUAL 0)
        message(FATAL_ERROR "selfhost fixture ${_name} run failed")
    endif()
    file(READ "${_fixture_out}" actual_output)
    file(READ "${WORK_DIR}/golden/${_name}.expected" expected_output)
    string(STRIP "${actual_output}" actual_output)
    string(STRIP "${expected_output}" expected_output)
    if(NOT actual_output STREQUAL expected_output)
        message(FATAL_ERROR "selfhost fixture ${_name} mismatch: '${actual_output}'")
    endif()
endforeach()
