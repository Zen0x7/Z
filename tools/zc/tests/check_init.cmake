if(NOT DEFINED PROJECT_DIR OR NOT EXISTS "${PROJECT_DIR}")
    message(FATAL_ERROR "Missing project directory: ${PROJECT_DIR}")
endif()

set(_expected_files
    "app/app.zlang"
    "native/zlang/runtime.h"
    "native/app/bootstrap.h"
    "native/app/bootstrap.c"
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
if(NOT _config MATCHES "libraries:")
    message(FATAL_ERROR "Generated zlang.yaml has no libraries section")
endif()

file(READ "${PROJECT_DIR}/native/app/bootstrap.c" _bootstrap)
if(NOT _bootstrap MATCHES "malloc" OR NOT _bootstrap MATCHES "free")
    message(FATAL_ERROR "Generated bootstrap has no allocator defaults")
endif()

file(READ "${PROJECT_DIR}/native/zlang/runtime.h" _runtime)
if(NOT _runtime MATCHES "zlang/runtime/runtime.h")
    message(FATAL_ERROR "Generated runtime header has no runtime include")
endif()
