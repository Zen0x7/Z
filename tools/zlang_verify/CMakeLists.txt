add_executable(zlang_verify_driver main.c)
set_target_properties(zlang_verify_driver PROPERTIES OUTPUT_NAME zlang_verify)
target_link_libraries(zlang_verify_driver PRIVATE zlang::compiler_core)

install(TARGETS zlang_verify_driver RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(ZLANG_BUILD_TESTS)
    add_test(NAME zlang.cli.verify_help COMMAND zlang_verify_driver)
    set_tests_properties(zlang.cli.verify_help PROPERTIES WILL_FAIL TRUE LABELS module:cli)
endif()
