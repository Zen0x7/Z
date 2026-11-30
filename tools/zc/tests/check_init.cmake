if(NOT DEFINED PROJECT_DIR OR NOT EXISTS "${PROJECT_DIR}")
    message(FATAL_ERROR "Missing project directory: ${PROJECT_DIR}")
endif()

set(_expected_files
    "app/app.zlang"
    "bootstrap/bootstrap.h"
    "bootstrap/bootstrap.c"
    "build/include/zlang/runtime/runtime.h"
    "CMakeLists.txt"
    "bin/.gitignore"
    "build/.gitignore"
    "zlang.yaml"
)

foreach(_relative ${_expected_files})
    set(_path "${PROJECT_DIR}/${_relative}")
    if(NOT EXISTS "${_path}")
        message(FATAL_ERROR "Missing generated file: ${_relative}")
    endif()
endforeach()

if(EXISTS "${PROJECT_DIR}/z.yaml")
    message(FATAL_ERROR "Generated project must use zlang.yaml")
endif()

file(READ "${PROJECT_DIR}/zlang.yaml" _config)
if(NOT _config MATCHES "modules:")
    message(FATAL_ERROR "Generated zlang.yaml has no modules section")
endif()
if(NOT _config MATCHES "c_output:")
    message(FATAL_ERROR "Generated zlang.yaml has no C output")
endif()
if(NOT _config MATCHES "executable_output:")
    message(FATAL_ERROR "Generated zlang.yaml has no executable output")
endif()
if(NOT _config MATCHES "bootstrap_header:")
    message(FATAL_ERROR "Generated zlang.yaml has no bootstrap header")
endif()

file(READ "${PROJECT_DIR}/bootstrap/bootstrap.c" _bootstrap)
if(NOT _bootstrap MATCHES "malloc" OR NOT _bootstrap MATCHES "free")
    message(FATAL_ERROR "Generated bootstrap has no allocator defaults")
endif()
file(READ "${PROJECT_DIR}/bootstrap/bootstrap.h" _bootstrap_header)
if(NOT _bootstrap_header MATCHES "ZLANG_ALLOCATE" OR NOT _bootstrap_header MATCHES "ZLANG_RELEASE")
    message(FATAL_ERROR "Generated bootstrap has no allocator hooks")
endif()

file(READ "${PROJECT_DIR}/build/include/zlang/runtime/runtime.h" _runtime)
if(NOT _runtime MATCHES "zlang/detail/inline.h")
    message(FATAL_ERROR "Generated project has no embedded runtime")
endif()
if(EXISTS "${PROJECT_DIR}/native")
    message(FATAL_ERROR "Generated project must not contain native/")
endif()
