# Compiles every documented Zlang example that declares a function body.
#
# A fenced `zlang` block is an example when it declares a function and shows a body. Blocks that
# only list signatures, grammar templates, elided bodies (`...`) or intentional errors are skipped
# on purpose: they document a shape, not a program.

cmake_policy(SET CMP0007 NEW)
cmake_policy(SET CMP0012 NEW)
cmake_policy(SET CMP0130 NEW)

if(NOT DEFINED ZLANG_COMPILE OR NOT DEFINED DOCS_DIR OR NOT DEFINED WORK_DIR)
    message(FATAL_ERROR "check_doc_examples requires ZLANG_COMPILE, DOCS_DIR and WORK_DIR")
endif()

file(GLOB_RECURSE _documents "${DOCS_DIR}/*.md")
get_filename_component(_root "${DOCS_DIR}" DIRECTORY)
if(EXISTS "${_root}/README.md")
    list(APPEND _documents "${_root}/README.md")
endif()
list(SORT _documents)

set(_ignored "specification/grammar.md;language/diagnostics.md")
set(_checked 0)
set(_skipped 0)
set(_failures "")
set(_opening "```zlang\n")
set(_closing "```")

foreach(_document IN LISTS _documents)
    set(_ignored_file FALSE)
    foreach(_marker IN LISTS _ignored)
        if(_document MATCHES "${_marker}$")
            set(_ignored_file TRUE)
        endif()
    endforeach()
    if(_ignored_file)
        continue()
    endif()

    file(READ "${_document}" _content)
    set(_consumed 0)
    while(1)
        string(FIND "${_content}" "${_opening}" _start)
        if(_start EQUAL -1)
            break()
        endif()
        string(SUBSTRING "${_content}" 0 ${_start} _prefix)
        string(REGEX MATCHALL "\n" _newlines "${_prefix}")
        list(LENGTH _newlines _prefix_lines)
        math(EXPR _line "${_consumed} + ${_prefix_lines} + 1")
        math(EXPR _body "${_start} + 8")
        string(SUBSTRING "${_content}" ${_body} -1 _rest)
        string(FIND "${_rest}" "${_closing}" _end)
        if(_end EQUAL -1)
            break()
        endif()
        string(SUBSTRING "${_rest}" 0 ${_end} _block)
        string(REGEX MATCHALL "\n" _inside_newlines "${_block}")
        list(LENGTH _inside_newlines _inside_lines)
        math(EXPR _consumed "${_line} + ${_inside_lines}")
        math(EXPR _next "${_end} + 3")
        string(SUBSTRING "${_rest}" ${_next} -1 _content)

        string(FIND "${_block}" "function " _has_function)
        string(FIND "${_block}" "..." _has_ellipsis)
        string(FIND "${_block}" "function <" _has_template)
        string(FIND "${_block}" "{" _has_body)
        set(_should_check FALSE)
        if(NOT _has_function EQUAL -1 AND _has_ellipsis EQUAL -1 AND _has_template EQUAL -1
           AND NOT _has_body EQUAL -1)
            set(_should_check TRUE)
        endif()

        if(NOT _should_check)
            math(EXPR _skipped "${_skipped} + 1")
        else()
            math(EXPR _checked "${_checked} + 1")
            file(WRITE "${WORK_DIR}/block.zlang" "${_block}\n")
            execute_process(
                COMMAND "${ZLANG_COMPILE}" "${WORK_DIR}/block.zlang" --emit-c
                        --c-output "${WORK_DIR}/block.c"
                RESULT_VARIABLE _result
                OUTPUT_VARIABLE _stdout
                ERROR_VARIABLE _stderr)
            if(NOT _result EQUAL 0 OR NOT EXISTS "${WORK_DIR}/block.c")
                string(APPEND _failures "${_document}:${_line}: ${_stdout}${_stderr}\n")
            endif()
            file(REMOVE "${WORK_DIR}/block.zlang" "${WORK_DIR}/block.c")
        endif()
    endwhile()
endforeach()

if(_checked EQUAL 0)
    message(FATAL_ERROR "no documentation examples were checked")
endif()
if(NOT _failures STREQUAL "")
    message(FATAL_ERROR "documentation examples do not compile:\n${_failures}")
endif()
message(STATUS "checked ${_checked} documentation examples, skipped ${_skipped} fragments")
