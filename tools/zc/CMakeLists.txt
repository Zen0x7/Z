add_executable(zlang_driver main.c modules.c)
set_target_properties(zlang_driver PROPERTIES OUTPUT_NAME zlang)
target_link_libraries(zlang_driver PRIVATE zlang::compiler_core)
target_compile_definitions(
    zlang_driver PRIVATE ZLANG_RUNTIME_INCLUDE_DIR="${CMAKE_SOURCE_DIR}/include")

install(TARGETS zlang_driver RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(ZLANG_BUILD_TESTS)
    configure_file(tests/emit_c.zlang ${CMAKE_CURRENT_BINARY_DIR}/emit_c.zlang COPYONLY)
    configure_file(tests/invalid_diagnostic.zlang
                   ${CMAKE_CURRENT_BINARY_DIR}/invalid_diagnostic.zlang COPYONLY)
    configure_file(tests/compiles.zlang ${CMAKE_CURRENT_BINARY_DIR}/compiles.zlang COPYONLY)
    configure_file(tests/comments.zlang ${CMAKE_CURRENT_BINARY_DIR}/comments.zlang COPYONLY)
    configure_file(tests/user_types.zlang ${CMAKE_CURRENT_BINARY_DIR}/user_types.zlang COPYONLY)
    configure_file(tests/multidimensional.zlang ${CMAKE_CURRENT_BINARY_DIR}/multidimensional.zlang COPYONLY)
    configure_file(tests/forward_calls.zlang ${CMAKE_CURRENT_BINARY_DIR}/forward_calls.zlang COPYONLY)
    configure_file(tests/tto.zlang ${CMAKE_CURRENT_BINARY_DIR}/tto.zlang COPYONLY)
    configure_file(tests/stateful_calls.zlang ${CMAKE_CURRENT_BINARY_DIR}/stateful_calls.zlang COPYONLY)
    configure_file(tests/program_options.zlang ${CMAKE_CURRENT_BINARY_DIR}/program_options.zlang COPYONLY)
    configure_file(tests/capabilities.zlang ${CMAKE_CURRENT_BINARY_DIR}/capabilities.zlang COPYONLY)
    configure_file(tests/jump.zlang ${CMAKE_CURRENT_BINARY_DIR}/jump.zlang COPYONLY)
    configure_file(tests/switch.zlang ${CMAKE_CURRENT_BINARY_DIR}/switch.zlang COPYONLY)
    configure_file(tests/match.zlang ${CMAKE_CURRENT_BINARY_DIR}/match.zlang COPYONLY)
    configure_file(tests/ternary.zlang ${CMAKE_CURRENT_BINARY_DIR}/ternary.zlang COPYONLY)
    configure_file(tests/bitwise.zlang ${CMAKE_CURRENT_BINARY_DIR}/bitwise.zlang COPYONLY)
    configure_file(tests/do_while.zlang ${CMAKE_CURRENT_BINARY_DIR}/do_while.zlang COPYONLY)
    configure_file(tests/range.zlang ${CMAKE_CURRENT_BINARY_DIR}/range.zlang COPYONLY)
    configure_file(tests/labeled_loops.zlang ${CMAKE_CURRENT_BINARY_DIR}/labeled_loops.zlang COPYONLY)
    configure_file(tests/interfaces.zlang ${CMAKE_CURRENT_BINARY_DIR}/interfaces.zlang COPYONLY)
    configure_file(tests/user_result.zlang ${CMAKE_CURRENT_BINARY_DIR}/user_result.zlang COPYONLY)
    configure_file(tests/self_edges.zlang ${CMAKE_CURRENT_BINARY_DIR}/self_edges.zlang COPYONLY)
    configure_file(tests/auto.zlang ${CMAKE_CURRENT_BINARY_DIR}/auto.zlang COPYONLY)
    configure_file(tests/constraints.zlang ${CMAKE_CURRENT_BINARY_DIR}/constraints.zlang COPYONLY)
    configure_file(tests/views.zlang ${CMAKE_CURRENT_BINARY_DIR}/views.zlang COPYONLY)
    configure_file(tests/variant_exhaustive.zlang ${CMAKE_CURRENT_BINARY_DIR}/variant_exhaustive.zlang COPYONLY)

    add_test(NAME zlang.cli.emit_c
             COMMAND $<TARGET_FILE:zlang_driver> ${CMAKE_CURRENT_BINARY_DIR}/emit_c.zlang --emit-c)
    add_test(NAME zlang.cli.emit_c.output
             COMMAND ${CMAKE_COMMAND}
                     -DEXPECTED_FILE=${CMAKE_CURRENT_BINARY_DIR}/emit_c.c
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_emit_c.cmake)
    set_tests_properties(zlang.cli.emit_c PROPERTIES LABELS module:cli)
    set_tests_properties(zlang.cli.emit_c.output PROPERTIES LABELS module:cli
                         DEPENDS zlang.cli.emit_c)

    file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/init_project")
    add_test(NAME zlang.cli.init
             COMMAND $<TARGET_FILE:zlang_driver> init ${CMAKE_CURRENT_BINARY_DIR}/init_project)
    set_tests_properties(zlang.cli.init PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.init.output
             COMMAND ${CMAKE_COMMAND}
                     -DPROJECT_DIR=${CMAKE_CURRENT_BINARY_DIR}/init_project
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_init.cmake)
    set_tests_properties(zlang.cli.init.output PROPERTIES LABELS module:cli
                                                          DEPENDS zlang.cli.init)

    add_test(NAME zlang.cli.init.compiles
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/init_project/app/app.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/init_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -DEXTRA_INCLUDE_DIR=${CMAKE_CURRENT_BINARY_DIR}/init_project
                     -DC_OUTPUT=build/app.c
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.init.compiles PROPERTIES LABELS module:cli
                                                            DEPENDS zlang.cli.init)

    add_test(NAME zlang.cli.explanations_complete
             COMMAND ${CMAKE_COMMAND}
                     -DDIAGNOSTICS_HEADER=${CMAKE_SOURCE_DIR}/compiler/include/zlang/compiler/diagnostics.h
                     -DDRIVER_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/main.c
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_explanations.cmake)
    set_tests_properties(zlang.cli.explanations_complete PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.emit_ast
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/moved_argument_return.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/ast_dump
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_ast_dump.cmake)
    set_tests_properties(zlang.cli.emit_ast PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.library_unit
             COMMAND $<TARGET_FILE:zlang_driver>
                     ${CMAKE_CURRENT_SOURCE_DIR}/tests/library_unit.zlang
                     --c-output ${CMAKE_CURRENT_BINARY_DIR}/library_unit.c)
    set_tests_properties(zlang.cli.library_unit PROPERTIES
                         PASS_REGULAR_EXPRESSION "no main function; wrote library unit"
                         LABELS module:cli)

    add_test(NAME zlang.cli.check
             COMMAND $<TARGET_FILE:zlang_driver> check
                     ${CMAKE_SOURCE_DIR}/examples/features/hello/main.zlang)
    set_tests_properties(zlang.cli.check PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.check_rejects
             COMMAND $<TARGET_FILE:zlang_driver> check
                     ${CMAKE_CURRENT_SOURCE_DIR}/tests/negative/unjoined_thread.zlang)
    set_tests_properties(zlang.cli.check_rejects PROPERTIES WILL_FAIL TRUE LABELS module:cli)

    add_test(NAME zlang.cli.explain
             COMMAND $<TARGET_FILE:zlang_driver> explain ZLANG3016)
    set_tests_properties(zlang.cli.explain PROPERTIES
                         PASS_REGULAR_EXPRESSION "borrowed owner crosses into spawned domain"
                         LABELS module:cli)

    add_test(NAME zlang.cli.explain_unknown
             COMMAND $<TARGET_FILE:zlang_driver> explain ZLANG9999)
    set_tests_properties(zlang.cli.explain_unknown PROPERTIES WILL_FAIL TRUE LABELS module:cli)

    add_test(NAME zlang.cli.wasm_sources
             COMMAND ${CMAKE_COMMAND}
                     -DCOMPILER_CMAKE=${CMAKE_SOURCE_DIR}/compiler/CMakeLists.txt
                     -DWASM_SCRIPT=${CMAKE_SOURCE_DIR}/tools/wasm/build-zc-wasm.sh
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_wasm_sources.cmake)
    set_tests_properties(zlang.cli.wasm_sources PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.selfhost
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../../selfhost
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/selfhost_project
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_selfhost.cmake)
    set_tests_properties(zlang.cli.selfhost PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.certificate
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DZLANG_VERIFY=$<TARGET_FILE:zlang_verify_driver>
                     -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/certificate_project
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/certificate_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_certificate.cmake)
    set_tests_properties(zlang.cli.certificate PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.diagnostic_format
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/invalid_diagnostic.zlang
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_diagnostic_format.cmake)
    set_tests_properties(zlang.cli.diagnostic_format PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.disable_comments
             COMMAND $<TARGET_FILE:zlang_driver> ${CMAKE_CURRENT_BINARY_DIR}/comments.zlang
                     --emit-c --disable-comments)
    add_test(NAME zlang.cli.disable_comments.output
             COMMAND ${CMAKE_COMMAND}
                     -DEMITTED_FILE=${CMAKE_CURRENT_BINARY_DIR}/comments.c
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_disable_comments.cmake)
    set_tests_properties(zlang.cli.disable_comments PROPERTIES LABELS module:cli)
    set_tests_properties(zlang.cli.disable_comments.output PROPERTIES LABELS module:cli
                                                                  DEPENDS zlang.cli.disable_comments)

    add_test(NAME zlang.cli.compiles_generated_c
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/compiles.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_generated_c PROPERTIES LABELS module:cli)



    add_test(NAME zlang.cli.compiles_variant_exhaustive
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/variant_exhaustive.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_variant_exhaustive PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_views
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/views.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_views PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_constraints
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/constraints.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_constraints PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_auto
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/auto.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_auto PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_self_edges
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/self_edges.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_self_edges PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_user_result
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/user_result.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_user_result PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_interfaces
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/interfaces.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_interfaces PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_labeled_loops
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/labeled_loops.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_labeled_loops PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_range
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/range.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_range PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_do_while
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/do_while.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_do_while PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_bitwise
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/bitwise.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_bitwise PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_ternary
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/ternary.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_ternary PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_match
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/match.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_match PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_switch
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/switch.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_switch PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_jump
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/jump.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_jump PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_capabilities
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/capabilities.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -DZLANG_EXTRA_FLAGS=--timing;--dump
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_capabilities PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_user_types
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/user_types.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_user_types PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_multidimensional
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/multidimensional.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_multidimensional PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_forward_calls
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/forward_calls.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_forward_calls PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.tto
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/tto.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_tto.cmake)
    set_tests_properties(zlang.cli.tto PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.compiles_stateful_calls
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_BINARY_DIR}/stateful_calls.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DC_COMPILER_FRONTEND=${CMAKE_C_COMPILER_FRONTEND_VARIANT}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_compile_generated_c.cmake)
    set_tests_properties(zlang.cli.compiles_stateful_calls PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.doc_examples
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DDOCS_DIR=${CMAKE_SOURCE_DIR}/site/content/docs
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/doc_examples
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_doc_examples.cmake)
    set_tests_properties(zlang.cli.doc_examples PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.negative_corpus
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/negative
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/negative_corpus
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_negative.cmake)
    set_tests_properties(zlang.cli.negative_corpus PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.specialization_limit
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/specialization_project/main.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/specialization_project
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_specialization_limit.cmake)
    set_tests_properties(zlang.cli.specialization_limit PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.starter
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE_DIR=${CMAKE_SOURCE_DIR}/starter
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/starter.expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/starter_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_starter.cmake)
    set_tests_properties(zlang.cli.starter PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.native_ownership
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/native_ownership_project
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/native_ownership_project/expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/native_ownership_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_ownership.cmake)
    set_tests_properties(zlang.cli.native_ownership PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.native
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project/main.zlang
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/native_project/expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/native_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DC_COMPILER_ID=${CMAKE_C_COMPILER_ID}
                     -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native.cmake)
    set_tests_properties(zlang.cli.native PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.modules
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/modules_project/main.zlang
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/modules_project/expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/modules_project
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_modules.cmake)
    set_tests_properties(zlang.cli.modules PROPERTIES LABELS module:cli)

    foreach(_case modules_cycle modules_escape)
        string(REPLACE "_" "." _label "${_case}")
        if(_case STREQUAL modules_cycle)
            set(_message "cyclic module import")
        else()
            set(_message "cannot resolve module import")
        endif()
        add_test(NAME zlang.cli.${_case}
                 COMMAND ${CMAKE_COMMAND}
                         -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${_case}_project/main.zlang
                         -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/${_case}_project
                         -DC_COMPILER=${CMAKE_C_COMPILER}
                         -DMESSAGE=${_message}
                         -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_modules_failure.cmake)
        set_tests_properties(zlang.cli.${_case} PROPERTIES LABELS module:cli)
    endforeach()

    add_test(NAME zlang.cli.io_read
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/io_read.zlang
                     -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/tests/io_read.input.txt
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/io_read.expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/io_read
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_io_read.cmake)
    set_tests_properties(zlang.cli.io_read PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.legacy_std_import
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/legacy_std_import.zlang
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/legacy_std_import
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DMESSAGE=cannot resolve module import
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_modules_failure.cmake)
    set_tests_properties(zlang.cli.legacy_std_import PROPERTIES LABELS module:cli)

    add_test(NAME zlang.cli.program_options
             COMMAND ${CMAKE_COMMAND}
                     -DZLANG_COMPILE=$<TARGET_FILE:zlang_driver>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/program_options.zlang
                     -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/program_options.expected.txt
                     -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/program_options
                     -DC_COMPILER=${CMAKE_C_COMPILER}
                     -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include
                     -DEXECUTABLE_SUFFIX=${CMAKE_EXECUTABLE_SUFFIX}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_program_options.cmake)
    set_tests_properties(zlang.cli.program_options PROPERTIES LABELS module:cli)

    if(ZLANG_SANITIZER_ENV)
        set_tests_properties(zlang.cli.emit_c zlang.cli.emit_c.output zlang.cli.diagnostic_format
                             zlang.cli.disable_comments zlang.cli.disable_comments.output
                             zlang.cli.compiles_generated_c zlang.cli.compiles_user_types
                             zlang.cli.compiles_views
                             zlang.cli.compiles_constraints
                             zlang.cli.compiles_auto
                             zlang.cli.compiles_self_edges
                             zlang.cli.compiles_multidimensional
                             zlang.cli.compiles_forward_calls
                             zlang.cli.tto
                             zlang.cli.compiles_stateful_calls
                             zlang.cli.native
                             zlang.cli.modules
                             zlang.cli.modules_cycle
                             zlang.cli.modules_escape
                             zlang.cli.legacy_std_import
                             zlang.cli.io_read
                             zlang.cli.program_options
                             PROPERTIES ENVIRONMENT "${ZLANG_SANITIZER_ENV}")
    endif()
endif()
