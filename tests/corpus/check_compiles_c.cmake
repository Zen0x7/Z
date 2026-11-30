# Compiles the C emitted for every `ok` corpus entry with the project warning set.

cmake_policy(SET CMP0012 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED SOURCE_ROOT OR NOT DEFINED MANIFEST
   OR NOT DEFINED C_COMPILER OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR
            "check_compiles_c requires ZLANG_COMPILE, SOURCE_ROOT, MANIFEST, C_COMPILER, WORK_DIR")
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
    if(NOT _expect STREQUAL "ok")
        continue()
    endif()
    corpus_materialize("${_target}" "${WORK_DIR}/work")
    execute_process(COMMAND "${ZLANG_COMPILE}" ${CORPUS_ARGUMENTS}
                    WORKING_DIRECTORY "${CORPUS_WORKDIR}"
                    RESULT_VARIABLE _emit OUTPUT_QUIET ERROR_VARIABLE _emit_error)
    if(NOT _emit EQUAL 0)
        string(APPEND _failures "${_target}: emission failed\n${_emit_error}\n")
        continue()
    endif()
    set(_include_flags "")
    foreach(_directory IN LISTS CORPUS_INCLUDES)
        list(APPEND _include_flags "-I${_directory}")
    endforeach()
    execute_process(COMMAND "${C_COMPILER}" -std=c11 -Wall -Wextra -Werror -Wno-unused-function
                            ${_include_flags} -c "${WORK_DIR}/work/case.c"
                            -o "${WORK_DIR}/work/case.o"
                    RESULT_VARIABLE _compile
                    OUTPUT_VARIABLE _compile_output
                    ERROR_VARIABLE _compile_error)
    if(NOT _compile EQUAL 0)
        string(APPEND _failures
               "${_target}: emitted C does not compile\n${_compile_output}${_compile_error}\n")
    else()
        math(EXPR _checked "${_checked} + 1")
    endif()
    file(REMOVE "${WORK_DIR}/work/case.c" "${WORK_DIR}/work/case.o")
endforeach()

if(NOT _failures STREQUAL "")
    message(FATAL_ERROR "generated C does not build:\n${_failures}")
endif()
if(_checked EQUAL 0)
    message(FATAL_ERROR "no emitted C was compiled")
endif()
message(STATUS "compiles_c: ${_checked} emitted translation units build with -Wall -Wextra -Werror")
