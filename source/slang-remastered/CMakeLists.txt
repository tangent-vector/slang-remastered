#
# The remastered library
#
# This file describes how to build four things:
#
# - The remastered library, which holds the remastered front end
# - The `slangc` that links that library
# - The executable that runs the unit tests of the front end
# - The executable that tests that the two families of diagnostic structs agree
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

# SCAFFOLD BEGIN: a stand-in for the build rule of the stack `b0-schema`, dropped at the rebase.
set(scaffold_fiddle_output_dir "${CMAKE_CURRENT_BINARY_DIR}/fiddle")
file(
    GLOB_RECURSE scaffold_fiddle_input_names
    CONFIGURE_DEPENDS
    RELATIVE "${slang_SOURCE_DIR}/source"
    "front-end/*.h"
    "front-end/*.cpp"
    "front-end-unit-test/*.h"
    "front-end-unit-test/*.cpp"
)
list(
    TRANSFORM scaffold_fiddle_input_names
    PREPEND "${slang_SOURCE_DIR}/source/"
    OUTPUT_VARIABLE scaffold_fiddle_inputs
)
list(
    TRANSFORM scaffold_fiddle_input_names
    APPEND ".fiddle"
    OUTPUT_VARIABLE scaffold_fiddle_outputs
)
list(
    TRANSFORM scaffold_fiddle_outputs
    PREPEND "${scaffold_fiddle_output_dir}/"
)
set(scaffold_fiddle_stamp "${scaffold_fiddle_output_dir}/.fiddle.stamp")
add_custom_command(
    OUTPUT ${scaffold_fiddle_stamp}
    BYPRODUCTS ${scaffold_fiddle_outputs}
    COMMAND
        ${CMAKE_COMMAND} -E make_directory
        "${scaffold_fiddle_output_dir}/slang-remastered/front-end"
        "${scaffold_fiddle_output_dir}/slang-remastered/front-end-unit-test"
    COMMAND
        slang-fiddle --templates-only -i "${slang_SOURCE_DIR}/source/" -o
        "${scaffold_fiddle_output_dir}/" ${scaffold_fiddle_input_names}
    COMMAND ${CMAKE_COMMAND} -E touch ${scaffold_fiddle_stamp}
    DEPENDS ${scaffold_fiddle_inputs} slang-fiddle
    WORKING_DIRECTORY ${slang_SOURCE_DIR}
    VERBATIM
)
add_library(
    slang-remastered-fiddle-output
    INTERFACE
    EXCLUDE_FROM_ALL
    ${scaffold_fiddle_stamp}
)
target_include_directories(
    slang-remastered-fiddle-output
    INTERFACE ${scaffold_fiddle_output_dir}
)
# SCAFFOLD END

#
# The remastered front end
#
# The front end is a static library, so that it is a unit that another library could link.
# `front-end/front-end.md` lists the headers that the front end may use, and the target
# links the two libraries that own the listed headers of `source/core` and
# `source/compiler-core`. Nothing in the build enforces the list.
#
# The front end also includes `source/slang/slang-diagnostic-infos.h`, whose declarations
# the build generates. The target links `slang-fiddle-output` for the include directory of
# those declarations, and so that the build generates them before it compiles the front
# end.
#
slang_add_target(
    front-end
    STATIC
    TARGET_NAME slang-remastered-front-end
    USE_EXTRA_WARNINGS
    LINK_WITH_PRIVATE
        core
        compiler-core
        slang-remastered-fiddle-output
        slang-fiddle-output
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
# The `DiagnosticInfo` objects, for a binary without the common objects
#
# `source/slang/slang-diagnostic-infos.cpp` defines the `DiagnosticInfo` object of each
# diagnostic. That file is one of the common objects, so the remastered library holds the
# definitions. The static library `slang-remastered-diagnostic-infos` compiles the file a
# second time, for a binary that links the front end without the common objects. The
# comment at the top of `source/slang/slang-diagnostic-infos.h` says what the build of
# such a binary needs, and what follows from a second copy of each object.
#
slang_add_target(
    ${slang_SOURCE_DIR}/source/slang
    STATIC
    TARGET_NAME slang-remastered-diagnostic-infos
    EXPLICIT_SOURCE ${slang_SOURCE_DIR}/source/slang/slang-diagnostic-infos.cpp
    LINK_WITH_PRIVATE core compiler-core slang-fiddle-output
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

#
# The unit tests of the remastered front end
#
# The `slang-remastered-front-end-unit-test` target builds the sources of
# `front-end-unit-test` into an executable that runs the unit tests of the front end.
# `slang-remastered.md` says why those tests have an executable of their own.
#
# The executable links the front end, and the `unit-test` object library, which defines
# the registry of the unit tests of an executable. It links neither compiler library, so
# it takes the `DiagnosticInfo` objects from `slang-remastered-diagnostic-infos`, and it
# links `slang-fiddle-output` for the include directory of the declarations that the build
# generates for those objects. The condition below is the one under which
# `tools/CMakeLists.txt` defines `unit-test`.
#
if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANG_RHI)
    slang_add_target(
        front-end-unit-test
        EXECUTABLE
        TARGET_NAME slang-remastered-front-end-unit-test
        LINK_WITH_PRIVATE
            core
            unit-test
            slang-remastered-front-end
            slang-remastered-fiddle-output
            slang-fiddle-output
            slang-remastered-diagnostic-infos
        FOLDER remastered
    )
endif()

#
# The test of the two families of diagnostic structs
#
# The `slang-remastered-diagnostic-families-test` target builds the source file of
# `diagnostic-families-test` into an executable that reports diagnostics through the
# structs of `Slang::Diagnostics` and through the structs of `SlangRemastered::Diagnostics`,
# and compares what a diagnostic sink writes. `slang-remastered.md` says why that test has
# an executable of its own.
#
# The common objects hold the first family and the front end holds the second, so the
# executable links what the remastered library links. Its source file includes headers of
# the compiler, so it is compiled with the arguments of the compiler's common objects.
#
if(SLANG_ENABLE_TESTS)
    slang_add_target(
        diagnostic-families-test
        EXECUTABLE
        TARGET_NAME slang-remastered-diagnostic-families-test
        ${slang_build_args}
        ${slang_link_args}
        LINK_WITH_PRIVATE
            slang-common-objects
            slang-remastered-shim
            slang-remastered-front-end
            slang-remastered-fiddle-output
            slang-no-embedded-core-module
            slang-no-embedded-core-module-source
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

# The test `slang-remastered-diagnostic-families-test` runs the executable of the same
# name, which exits with code 0 when the two structs of each diagnostic that it compares
# agree.
if(TARGET slang-remastered-diagnostic-families-test)
    add_test(
        NAME slang-remastered-diagnostic-families-test
        COMMAND slang-remastered-diagnostic-families-test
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
