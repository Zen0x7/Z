if(NOT COMPILER_CMAKE OR NOT WASM_SCRIPT)
    message(FATAL_ERROR "check_wasm_sources.cmake requires COMPILER_CMAKE and WASM_SCRIPT")
endif()

file(READ "${COMPILER_CMAKE}" _compiler_cmake)
file(READ "${WASM_SCRIPT}" _wasm_script)

string(REGEX MATCH "add_library\\(zlang_compiler_core STATIC([^)]*)\\)" _core_block "${_compiler_cmake}")
if(NOT _core_block)
    message(FATAL_ERROR "cannot find the zlang_compiler_core source list")
endif()
string(REGEX MATCHALL "src/[a-z0-9_]+\\.c" _core_sources "${_core_block}")
list(REMOVE_DUPLICATES _core_sources)

set(_missing)
foreach(_source IN LISTS _core_sources)
    string(FIND "${_wasm_script}" "compiler/${_source}" _position)
    if(_position LESS 0)
        list(APPEND _missing "${_source}")
    endif()
endforeach()

if(_missing)
    string(REPLACE ";" ", " _missing_text "${_missing}")
    message(FATAL_ERROR "build-zc-wasm.sh is missing core sources: ${_missing_text}")
endif()

message(STATUS "wasm source list matches the compiler core")
