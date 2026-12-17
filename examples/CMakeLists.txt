# Sources

set(ULIB_EXAMPLES_SRC_DIR "${ULIB_EXAMPLES_DIR}/src")

# Example targets

add_custom_target(ulib-examples COMMENT "Build the examples")
file(GLOB examples CONFIGURE_DEPENDS "${ULIB_EXAMPLES_SRC_DIR}/*.c")

foreach(example ${examples})
    get_filename_component(example_name "${example}" NAME_WE)
    string(REPLACE "_" "-" example_name "${example_name}")
    set(example_target "ulib-example-${example_name}")
    add_executable("${example_target}")
    target_sources("${example_target}" PRIVATE "${example}")
    target_link_libraries("${example_target}" PRIVATE ulib ulib-internal)
    if(ULIB_CLANG_TIDY)
        clang_tidy_check("${example_target}")
    endif()
    add_dependencies(ulib-examples "${example_target}")
    if(ULIB_TESTS)
        add_test(NAME "Example: ${example_name}" COMMAND "${example_target}")
    endif()
endforeach()
