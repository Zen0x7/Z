if(NOT ZLANG_COMPILE OR NOT SOURCE OR NOT WORK_DIR)
    message(FATAL_ERROR "check_specialization_limit.cmake requires ZLANG_COMPILE, SOURCE and WORK_DIR")
endif()
get_filename_component(_project_dir "${SOURCE}" DIRECTORY)
file(MAKE_DIRECTORY "${WORK_DIR}")
file(COPY "${_project_dir}/" DESTINATION "${WORK_DIR}")
execute_process(
    COMMAND "${ZLANG_COMPILE}" main.zlang --emit-c
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE exit_code
    ERROR_VARIABLE error_output
    OUTPUT_QUIET)
if(NOT error_output MATCHES "ZLANG3019")
    message(FATAL_ERROR "expected ZLANG3019, got '${error_output}' (exit ${exit_code})")
endif()
