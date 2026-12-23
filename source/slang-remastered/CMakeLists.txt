#
# The remastered library
#
# This file describes how to build three things:
#
# - The remastered library, which holds the remastered front end
# - The `slangc` that links that library
# - The executable that runs the unit tests of the front end
#
# `slang-remastered.md` describes the library, and `source/slang/compiler.md` defines the
# legacy library, which the `slang` target builds.
#
# The remastered library has the same output name as the legacy library, and its `slangc`
# has the same output name as the `slangc` that links the legacy library. We keep the two
# sets of outputs apart by directory: the targets of the remastered library and of its
# `slangc` pass `OUTPUT_DIR remastered`, which puts their outputs under `remastered` in the
# build directory. The other targets in this file have output names of their own.
#

#
# This file compiles the shim with the build arguments of the compiler's common objects,
# links the remastered library with the link arguments, the interface arguments, and the
# version properties of the legacy library, and builds its `slangc` with the build arguments
# of the other `slangc`. `source/slang/CMakeLists.txt` and `source/slangc/CMakeLists.txt`
# define the lists of those arguments and properties, and make the lists visible to the
# directories that the top-level `CMakeLists.txt` adds after them. We stop the configuration
# when one of the lists is not defined, which happens when the top-level file adds this
# directory before one of those two.
#
set(inherited_list_variables
    slang_build_args
    slang_link_args
    slang_interface_args
    slang_library_version_properties
)
if(SLANG_ENABLE_SLANGC)
    list(APPEND inherited_list_variables slangc_build_args)
endif()
foreach(inherited_list_variable ${inherited_list_variables})
    if(NOT DEFINED ${inherited_list_variable})
        message(
            FATAL_ERROR
            "${inherited_list_variable} is not defined. source/slang/CMakeLists.txt or source/slangc/CMakeLists.txt defines it, so the top-level CMakeLists.txt has to add both of those directories before source/slang-remastered."
        )
    endif()
endforeach()

#
# The generated code of the remastered front end
#
# A source file of the front end, or of its unit tests, can hold a text template, from
# which the `slang-fiddle` tool generates code that the file includes.
# `front-end/front-end.md` describes that arrangement, and says why the custom command
# below passes `--templates-only` to the tool. The command runs the tool over every `.h`
# and `.cpp` file of the two directories, and the tool writes a generated file for each of
# them under `fiddle` in this directory of the build.
#
set(fiddle_input_dir "${slang_SOURCE_DIR}/source")
set(fiddle_output_dir "${CMAKE_CURRENT_BINARY_DIR}/fiddle")

# The options of the tool have a variable of their own, because a test at the end of this
# file runs the tool with the same options.
set(fiddle_options --templates-only)

# The tool takes the name of each input file relative to `source`, and gives the generated
# file that name with `.fiddle` appended. A source file therefore includes its generated
# file by a name such as `slang-remastered/front-end/<file>.fiddle`.
file(
    GLOB_RECURSE fiddle_input_names
    CONFIGURE_DEPENDS
    RELATIVE "${fiddle_input_dir}"
    "front-end/*.h"
    "front-end/*.cpp"
    "front-end-unit-test/*.h"
    "front-end-unit-test/*.cpp"
)
list(
    TRANSFORM fiddle_input_names
    PREPEND "${fiddle_input_dir}/"
    OUTPUT_VARIABLE fiddle_inputs
)
list(
    TRANSFORM fiddle_input_names
    APPEND ".fiddle"
    OUTPUT_VARIABLE fiddle_outputs
)
list(TRANSFORM fiddle_outputs PREPEND "${fiddle_output_dir}/")

# A text template loads a Lua file by its path from the root of the repository, and only
# the text of the template says which files it loads. The command therefore depends on
# every Lua file under `source`, so that an edit to a Lua file that a template loads
# makes the command run again.
file(GLOB_RECURSE fiddle_lua_inputs CONFIGURE_DEPENDS "${fiddle_input_dir}/*.lua")

# The tool does not create the directory of a generated file, so the command creates the
# directory of each one before it runs the tool.
set(fiddle_output_parent_dirs)
foreach(fiddle_output ${fiddle_outputs})
    cmake_path(GET fiddle_output PARENT_PATH fiddle_output_parent_dir)
    list(APPEND fiddle_output_parent_dirs "${fiddle_output_parent_dir}")
endforeach()
list(REMOVE_DUPLICATES fiddle_output_parent_dirs)

# The tool writes a generated file only when the content of the file changes, so that the
# build does not compile again what includes an unchanged file. A generated file can
# therefore be older than an input of the command, and cannot show that the command is up
# to date. The output of the command is a stamp file, which the command touches whenever
# it runs, and the generated files are its byproducts.
#
# The command runs the tool in the root of the repository, which is where the tool looks
# for the Lua file that a template loads.
set(fiddle_stamp "${fiddle_output_dir}/.fiddle.stamp")
add_custom_command(
    OUTPUT ${fiddle_stamp}
    BYPRODUCTS ${fiddle_outputs}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${fiddle_output_parent_dirs}
    COMMAND
        slang-fiddle ${fiddle_options} -i "${fiddle_input_dir}/" -o
        "${fiddle_output_dir}/" ${fiddle_input_names}
    COMMAND ${CMAKE_COMMAND} -E touch ${fiddle_stamp}
    DEPENDS ${fiddle_inputs} ${fiddle_lua_inputs} slang-fiddle
    WORKING_DIRECTORY ${slang_SOURCE_DIR}
    VERBATIM
)

# The `slang-remastered-fiddle-output` target stands for the generated files. The build
# compiles a target that links it after the command above has run, and gives that target
# the directory of the generated files as an include directory.
add_library(
    slang-remastered-fiddle-output
    INTERFACE
    EXCLUDE_FROM_ALL
    ${fiddle_stamp}
)
set_target_properties(
    slang-remastered-fiddle-output
    PROPERTIES FOLDER remastered
)
target_include_directories(
    slang-remastered-fiddle-output
    INTERFACE ${fiddle_output_dir}
)

#
# The remastered front end
#
# The front end is a static library, so that it is a unit that another library could link.
# `front-end/front-end.md` lists the headers that the front end may use, and the target
# links the two libraries that own the listed headers of `source/core` and
# `source/compiler-core`. Nothing in the build enforces the list.
#
# The target links `slang-remastered-fiddle-output` publicly, because a header of the
# front end can include a generated file, so every target that links the front end needs
# the generated files as well.
#
slang_add_target(
    front-end
    STATIC
    TARGET_NAME slang-remastered-front-end
    USE_EXTRA_WARNINGS
    LINK_WITH_PRIVATE core compiler-core
    LINK_WITH_PUBLIC slang-remastered-fiddle-output
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

#
# The shim
#
# The shim is an object library, so the remastered library links every definition in it,
# and the linker reports a definition that the common objects define as well. It is compiled
# with the arguments of the compiler's common objects, because it defines functions that the
# compiler's headers declare.
#
slang_add_target(
    shim
    OBJECT
    TARGET_NAME slang-remastered-shim
    ${slang_build_args}
    ${slang_link_args}
    LINK_WITH_PRIVATE slang-remastered-front-end
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

#
# The remastered library
#
# The library links the compiler's common objects without the legacy front-end objects. It
# has no builtin modules, so it links the object files that stand for an absent core module
# and for absent core-module source code. It takes the version properties of the legacy
# library, so that the files of the two libraries have the same name on every platform.
#
slang_add_target(
    .
    ${SLANG_LIB_TYPE}
    TARGET_NAME slang-remastered
    OUTPUT_NAME slang-compiler
    OUTPUT_DIR remastered
    EXPORT_MACRO_PREFIX SLANG
    ${slang_link_args}
    ${slang_interface_args}
    LINK_WITH_PRIVATE
        slang-common-objects
        slang-remastered-shim
        slang-remastered-front-end
        slang-no-embedded-core-module
        slang-no-embedded-core-module-source
    NO_SOURCE
    FOLDER remastered
)
set_target_properties(
    slang-remastered
    PROPERTIES ${slang_library_version_properties}
)

#
# The `slangc` that links the remastered library
#
# The `slangc-remastered` target builds the sources of `source/slangc` with
# `slangc_build_args`, the arguments that every `slangc` is built with. It links the
# remastered library where the `slangc` target links the legacy library. It has neither
# that target's dependencies on builtin modules, which the remastered library does not
# have, nor its installation: an installation has one directory for libraries and one for
# tools, where the remastered library and its `slangc` would replace the legacy ones of the
# same name.
#
if(SLANG_ENABLE_SLANGC)
    slang_add_target(
        ${slang_SOURCE_DIR}/source/slangc
        EXECUTABLE
        TARGET_NAME slangc-remastered
        OUTPUT_NAME slangc
        OUTPUT_DIR remastered
        ${slangc_build_args}
        LINK_WITH_PRIVATE core slang-remastered Threads::Threads
        FOLDER remastered
    )
endif()

#
# The unit tests of the remastered front end
#
# The `slang-remastered-front-end-unit-test` target builds the sources of
# `front-end-unit-test` into an executable that runs the unit tests of the front end.
# `slang-remastered.md` says why those tests have an executable of their own.
#
# The executable links the front end, and the `unit-test` object library, which defines
# the registry of the unit tests of an executable. The condition below is the one under
# which `tools/CMakeLists.txt` defines `unit-test`. The source files of the executable can
# hold text templates, and the executable gets their generated files as it gets those of
# the front end, by linking the front end.
#
if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANG_RHI)
    slang_add_target(
        front-end-unit-test
        EXECUTABLE
        TARGET_NAME slang-remastered-front-end-unit-test
        LINK_WITH_PRIVATE core unit-test slang-remastered-front-end
        FOLDER remastered
    )
endif()

#
# Tests
#
# `slang-remastered.md` says why the tests of `slangc` run under CTest and not under
# `slang-test`. The top-level `CMakeLists.txt` does not enable testing for the whole build,
# so this directory enables it for its own tests.
#
if(SLANG_ENABLE_TESTS)
    enable_testing()
endif()

# The test `slang-remastered-front-end-unit-test` runs the executable of the same name,
# which exits with code 0 when it has run at least one unit test and none has failed.
if(TARGET slang-remastered-front-end-unit-test)
    add_test(
        NAME slang-remastered-front-end-unit-test
        COMMAND slang-remastered-front-end-unit-test
    )
endif()

# The test `slang-remastered-fiddle-rejects-macro` runs the `slang-fiddle` tool, with the
# options of the command that generates the code of the front end, on a file that invokes
# the `FIDDLE()` macro. It checks that the tool exits with code 1 and reports the name of
# the macro. Without `--templates-only`, the tool would scrape the file and exit with
# code 0.
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-fiddle-rejects-macro
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=1
            "-DEXPECTED_OUTPUT_REGEX=the name 'FIDDLE' may appear in an input file only"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slang-fiddle> ${fiddle_options} -i
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/ -o ${fiddle_output_dir}/
            invokes-fiddle-macro.h
    )
endif()

if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANGC)
    # The test `slangc-remastered-reports-remastered-front-end` checks that the `slangc` in
    # the `remastered` directory reports the remastered front end. Another name would show
    # that this `slangc` loads the legacy library, which has the same file name.
    add_test(
        NAME slangc-remastered-reports-remastered-front-end
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=0
            -DEXPECTED_OUTPUT_REGEX=^remastered$ -P
            ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slangc-remastered> -print-front-end
    )

    # The test `slangc-remastered-rejects-source` checks that the same `slangc` rejects a
    # source file with the `front-end-cannot-compile-source` diagnostic, error 137, as its
    # whole output. It also checks for exit code 2, with which `slangc` reports a compilation
    # that failed with diagnostics. Exit code 3 would report an internal error, which is how
    # a call to one of the shim's stubs ends. The test holds for as long as the remastered
    # front end cannot compile source code.
    add_test(
        NAME slangc-remastered-rejects-source
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=2
            "-DEXPECTED_OUTPUT_REGEX=^error\\[E00137\\]: the 'remastered' front end cannot compile source code$"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slangc-remastered>
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/rejected-source.slang
    )
endif()
