if(NOT DIAGNOSTICS_HEADER OR NOT DRIVER_SOURCE)
    message(FATAL_ERROR "check_explanations.cmake requires DIAGNOSTICS_HEADER and DRIVER_SOURCE")
endif()

file(READ "${DIAGNOSTICS_HEADER}" _header)
file(READ "${DRIVER_SOURCE}" _driver)

string(REGEX MATCHALL "#define ZLANG_DIAGNOSTIC_[A-Z0-9_]+ [0-9]+U" _definitions "${_header}")
set(_missing)
foreach(_definition IN LISTS _definitions)
    string(REGEX REPLACE "^#define (ZLANG_DIAGNOSTIC_[A-Z0-9_]+) .*$" "\\1" _name "${_definition}")
    string(FIND "${_driver}" "${_name}," _position)
    if(_position LESS 0)
        list(APPEND _missing "${_name}")
    endif()
endforeach()

if(_missing)
    string(REPLACE ";" ", " _missing_text "${_missing}")
    message(FATAL_ERROR "zlang explain has no entry for: ${_missing_text}")
endif()

message(STATUS "every diagnostic code has an explanation")
