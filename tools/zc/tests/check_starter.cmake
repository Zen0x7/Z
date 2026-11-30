if(NOT ZLANG_COMPILE OR NOT SOURCE_DIR OR NOT EXPECTED OR NOT WORK_DIR OR NOT C_COMPILER)
    message(FATAL_ERROR "check_starter.cmake requires ZLANG_COMPILE, SOURCE_DIR, EXPECTED, WORK_DIR and C_COMPILER")
endif()
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${SOURCE_DIR}/" DESTINATION "${WORK_DIR}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "ZLANG_CC=${C_COMPILER}" "${ZLANG_COMPILE}" app/app.zlang
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE compile_result OUTPUT_VARIABLE compile_output ERROR_VARIABLE compile_error)
if(NOT compile_result EQUAL 0)
    message(FATAL_ERROR "starter failed: ${compile_error}${compile_output}")
endif()
execute_process(COMMAND "${WORK_DIR}/app/app" WORKING_DIRECTORY "${WORK_DIR}"
                RESULT_VARIABLE run_result OUTPUT_VARIABLE actual ERROR_VARIABLE run_error)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "starter executable failed: ${run_error}")
endif()
file(READ "${EXPECTED}" expected)
string(STRIP "${expected}" expected)
string(STRIP "${actual}" actual)
if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "starter output mismatch\n--- expected ---\n${expected}\n--- actual ---\n${actual}")
endif()
