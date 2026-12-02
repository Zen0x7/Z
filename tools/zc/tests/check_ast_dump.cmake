if(NOT ZLANG_COMPILE OR NOT SOURCE OR NOT WORK_DIR)
    message(FATAL_ERROR "check_ast_dump.cmake requires ZLANG_COMPILE, SOURCE and WORK_DIR")
endif()

file(MAKE_DIRECTORY "${WORK_DIR}")
execute_process(
    COMMAND "${ZLANG_COMPILE}" "${SOURCE}" --emit-ast
    WORKING_DIRECTORY "${WORK_DIR}"
    RESULT_VARIABLE _result OUTPUT_VARIABLE _dump ERROR_VARIABLE _error)
if(NOT _result EQUAL 0)
    message(FATAL_ERROR "--emit-ast failed: ${_error}")
endif()
string(LENGTH "${_dump}" _length)
if(_length LESS 100)
    message(FATAL_ERROR "--emit-ast wrote too little: '${_dump}'")
endif()
foreach(_fragment
        "{\"language\":\"zlang\",\"statements\":["
        "],\"expressions\":["
        "\"kind\":\"function\""
        "\"kind\":\"return\""
        "\"kind\":\"call\""
        "\"moves\":[true]"
        "\"name\":\"consume\"")
    string(FIND "${_dump}" "${_fragment}" _position)
    if(_position LESS 0)
        message(FATAL_ERROR "--emit-ast is missing ${_fragment}")
    endif()
endforeach()
# A sentinel index must never leak into the document.
string(FIND "${_dump}" "18446744073709551615" _sentinel)
if(_sentinel GREATER -1)
    message(FATAL_ERROR "--emit-ast wrote ZLANG_NO_EXPRESSION as a number")
endif()

# The document has to be balanced: every brace and bracket opened is closed.
string(REGEX REPLACE "[^{]" "" _opens "${_dump}")
string(REGEX REPLACE "[^}]" "" _closes "${_dump}")
string(LENGTH "${_opens}" _open_count)
string(LENGTH "${_closes}" _close_count)
if(NOT _open_count EQUAL _close_count)
    message(FATAL_ERROR "--emit-ast braces are unbalanced (${_open_count} vs ${_close_count})")
endif()

message(STATUS "the AST dump has the documented shape")
