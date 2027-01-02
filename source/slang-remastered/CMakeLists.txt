#
# The remastered library
#
# This file describes how to build nine things:
#
# - The remastered library, which holds the remastered front end
# - The `slangc` that links that library
# - The `slang-test` that links that library
# - The copies of the libraries that those two programs load at run time
# - The executable that runs the unit tests of the front end
# - The dump tool `slang-remastered-dump`, which shows what the front end makes of a
#   source file
# - Lowering, which turns a checked module into IR
# - The IR dump tool `slang-remastered-ir-dump`, which shows the IR that lowering makes
#   of a source file
# - The library of what the two dump tools share
#
# The file also defines the build steps that generate code for the front end and for its
# unit tests.
#
# `slang-remastered.md` describes the library, and `source/slang/compiler.md` defines the
# legacy library, which the `slang` target builds.
#
# The remastered library has the same output name as the legacy library, and its `slangc`
# and its `slang-test` have the same output names as the programs that link the legacy
# library. We keep the two sets of outputs apart by directory: the targets of the
# remastered library, of its `slangc`, and of its `slang-test` pass `OUTPUT_DIR remastered`,
# which puts their outputs under `remastered` in the build directory. The two dump tools
# pass it as well, so that they stand beside the `slangc` of the front end that they show.
# Every other target in this file that has an output file has an output name of its own.
#

#
# This file compiles the shim with the build arguments of the compiler's common objects,
# links the remastered library with the link arguments, the interface arguments, and the
# version properties of the legacy library, and builds its `slangc` and its `slang-test`
# with the build arguments of the other `slangc` and of the other `slang-test`.
# `source/slang/CMakeLists.txt`, `source/slangc/CMakeLists.txt`, and `tools/CMakeLists.txt`
# define the lists of those arguments and properties, and make the lists visible to the
# directories that the top-level `CMakeLists.txt` adds after them. We stop the configuration
# when one of the lists is not defined, which happens when the top-level file adds this
# directory before one of those three.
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
if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANG_RHI)
    list(
        APPEND
        inherited_list_variables
        slang_test_build_args
        slang_test_link_libraries
    )
endif()
foreach(inherited_list_variable ${inherited_list_variables})
    if(NOT DEFINED ${inherited_list_variable})
        message(
            FATAL_ERROR
            "${inherited_list_variable} is not defined. source/slang/CMakeLists.txt, source/slangc/CMakeLists.txt, or tools/CMakeLists.txt defines it, so the top-level CMakeLists.txt has to add those three directories before source/slang-remastered."
        )
    endif()
endforeach()

#
# The generated code of the remastered front end
#
# A source file of the front end, or of its unit tests, can hold a text template, from
# which the `slang-fiddle` tool generates code that the file includes.
# `front-end/front-end.md` describes that arrangement. The function below defines the
# build step that runs the tool over the source files of one directory. The front end and
# its unit tests each have a step of their own, so that the tool's error for a `.h` or
# `.cpp` file of the unit tests cannot fail a build of the front end. Each step still
# depends on every Lua file under `source`, as the comment on `fiddle_lua_inputs` says.
#
# `source/slang/CMakeLists.txt` defines a step of the same form for the source files of
# `source/slang`, and the target of that step is `slang-fiddle-output`. That step runs
# the tool without the `--templates-only` option, which the steps of this file pass.
#

# The tool writes the generated files of every step under the following directory, which
# is the include directory in which a source file finds its generated file.
set(fiddle_output_dir "${CMAKE_CURRENT_BINARY_DIR}/fiddle")

# These options say how the tool treats an input file, as distinct from the options that
# say where its files are. `front-end/front-end.md` says why the steps pass
# `--templates-only`. The options have a variable of their own because the test
# `slang-remastered-fiddle-rejects-macro` passes them as well, so that it runs the tool
# with the options with which the steps run it.
set(fiddle_mode_options --templates-only)

# A text template loads a Lua file by its path from the root of the repository, and only
# the text of the template says which files it loads. Each step therefore depends on
# every Lua file under `source`, which holds the Lua files of the compiler, so that an
# edit to a Lua file that a template loads makes the step run again.
# `front-end/front-end.md` tells the author of a template to load no other Lua file.
file(
    GLOB_RECURSE fiddle_lua_inputs
    CONFIGURE_DEPENDS
    "${slang_SOURCE_DIR}/source/*.lua"
)

# Add the target `target`, which stands for the files that `slang-fiddle` generates
# from the text templates in the `.h` and `.cpp` files under `directory`.
#
# `directory` is the path of a directory from the directory of this file. The directories
# of two calls must not overlap, because two steps would then generate the same file.
#
# The build generates those files before it compiles a target that links `target`, and it
# gives such a target the directory of the generated files as an include directory.
#
function(add_fiddle_output_target target directory)
    # The tool takes the name of each input file relative to the prefix that its `-i`
    # option gives, and gives the generated file that name with `.fiddle` appended. We
    # choose `source` as the prefix, so that a source file includes its generated file by
    # a path from `source`, such as `slang-remastered/front-end/<file>.h.fiddle`, which is
    # how it includes a header of another directory.
    set(input_prefix "${slang_SOURCE_DIR}/source/")
    file(
        GLOB_RECURSE input_names
        CONFIGURE_DEPENDS
        RELATIVE "${input_prefix}"
        "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/*.cpp"
    )
    list(TRANSFORM input_names PREPEND "${input_prefix}" OUTPUT_VARIABLE inputs)
    list(TRANSFORM input_names APPEND ".fiddle" OUTPUT_VARIABLE outputs)
    list(TRANSFORM outputs PREPEND "${fiddle_output_dir}/")

    # The tool does not create the directory of a generated file, so the custom command
    # below, which is the step, creates the directory of each one before it runs the tool.
    set(output_parent_dirs)
    foreach(output ${outputs})
        cmake_path(GET output PARENT_PATH output_parent_dir)
        list(APPEND output_parent_dirs "${output_parent_dir}")
    endforeach()
    list(REMOVE_DUPLICATES output_parent_dirs)

    # The tool writes a generated file only when the content of the file changes, so that
    # the build does not compile again what includes an unchanged file. A generated file
    # can therefore be older than an input of the command, and cannot show that the
    # command is up to date. The output of the command is therefore a stamp file, which is
    # an empty file that the command touches when the tool has run. The command names the
    # generated files as its byproducts, which tells the build system which command
    # writes them.
    #
    # The tool can also overwrite an input file, to put in the lines that include the
    # generated code. The command touches the stamp file after the tool has run, so that
    # the stamp file is newer than an input file that the tool has just written. The
    # command also creates the directory of the stamp file. That directory is not an
    # ancestor of the directory of a generated file when `directory` is a path of more
    # than one name, and nothing else would create it when `directory` holds no `.h` or
    # `.cpp` file.
    #
    # The command runs the tool in the root of the repository, which is where the tool
    # looks for the Lua file that a template loads. It depends on the tool as well as on
    # the files that the tool reads, so that the step runs again when the tool changes.
    set(stamp "${fiddle_output_dir}/${directory}.stamp")
    cmake_path(GET stamp PARENT_PATH stamp_dir)
    add_custom_command(
        OUTPUT ${stamp}
        BYPRODUCTS ${outputs}
        COMMAND
            ${CMAKE_COMMAND} -E make_directory ${stamp_dir}
            ${output_parent_dirs}
        COMMAND
            slang-fiddle ${fiddle_mode_options} -i "${input_prefix}" -o
            "${fiddle_output_dir}/" ${input_names}
        COMMAND ${CMAKE_COMMAND} -E touch ${stamp}
        DEPENDS ${inputs} ${fiddle_lua_inputs} slang-fiddle
        WORKING_DIRECTORY ${slang_SOURCE_DIR}
        VERBATIM
    )

    # The target has the stamp file as its source, so the build runs the step before it
    # builds the target, and it builds a target that links this one afterward. The target
    # is not part of `all`, so that the build runs the step only for a target that needs
    # the generated files.
    add_library(${target} INTERFACE EXCLUDE_FROM_ALL ${stamp})
    set_target_properties(${target} PROPERTIES FOLDER remastered)
    target_include_directories(${target} INTERFACE ${fiddle_output_dir})
endfunction()

add_fiddle_output_target(slang-remastered-front-end-fiddle-output front-end)

#
# The remastered front end
#
# The front end is a static library, so that it is a unit that another library could link.
# `slang_remastered_front_end_allowed_paths`, below, lists the headers that the front end
# may use, and the target links the two libraries that own the listed headers of
# `source/core` and `source/compiler-core`. It links `slang-fiddle-output` for the
# declarations that the build generates for `source/slang/slang-diagnostic-infos.h`, which
# is on the list. It links that target publicly, because a header of the front end can
# include `slang-remastered-imported-diagnostic-names.h`, which includes
# `slang-diagnostic-infos.h`, so every target that includes such a header needs the
# include directory of those generated declarations as well. Nothing in the build
# enforces the list. The CTest test `slang-remastered-front-end-passes-check-of-uses`
# checks the files of the front end against it, as `front-end/front-end.md` describes,
# and a build does not run that test.
#
# The target also links `slang-remastered-front-end-fiddle-output`, which stands for the
# files that `slang-fiddle` generates from the front end's own source files. It links
# that target publicly, because a header of the front end can include its generated file,
# so every target that links the front end needs those generated files as well.
#
slang_add_target(
    front-end
    STATIC
    TARGET_NAME slang-remastered-front-end
    USE_EXTRA_WARNINGS
    LINK_WITH_PRIVATE core compiler-core
    LINK_WITH_PUBLIC slang-fiddle-output slang-remastered-front-end-fiddle-output
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

# The definition of the front end's build target lists what the front end may use from the
# rest of the source tree (`docs/remastered/README.md`, "A separable front end"). The list
# below holds the headers. Each entry is an allowed path: a header, or a directory of
# headers, that a file of the front end may include, as a path from the root of the
# repository. The comment on an entry says what the front end is expected to need the
# entry for, and does not narrow the permission. `front-end/front-end.md` says which Lua
# files a text template of the front end may load, and what the front end does not use.
#
set(slang_remastered_front_end_allowed_paths
    # Containers, strings, reference counting, memory arenas, and assertions
    source/core
    # Source locations, source files, and the source manager
    source/compiler-core/slang-source-loc.h
    # Diagnostic sinks
    source/compiler-core/slang-diagnostic-sink.h
    # `GenericDiagnostic`, the form in which a sink takes a diagnostic
    source/compiler-core/slang-rich-diagnostics-render.h
    # The diagnostics of the lexer of `source/compiler-core`, so that the front end can
    # report the same conditions under the same diagnostic IDs
    source/compiler-core/slang-core-diagnostics.h
    # The `DiagnosticInfo` object of each diagnostic, so that the front end can report a
    # diagnostic under the diagnostic ID, the severity, and the name that the rest of the
    # compiler gives it. This header includes no other header of `source/slang`, so it
    # brings in no other declaration of that directory.
    source/slang/slang-diagnostic-infos.h
    # Names and name pools
    source/compiler-core/slang-name.h
    # Result codes and enumerations
    include/slang.h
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
    LINK_WITH_PRIVATE slang-remastered-front-end slang-remastered-lowering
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
        slang-remastered-lowering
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
# The `slang-test` that links the remastered library
#
# `slang-test` compiles most tests inside its own process, with the compiler library that
# it links, so the `slang-test` of the legacy library cannot test the remastered front end.
# The `slang-test-remastered` target builds the sources of `tools/slang-test` with
# `slang_test_build_args`, the arguments that every `slang-test` is built with, and links
# the remastered library where the `slang-test` target links the legacy library. The
# target has the condition of the `slang-test` target, whose sources include headers of
# `slang-rhi`.
#
# The target requires none of the programs and libraries that the `slang-test` target
# requires for the kinds of test that do not compile inside its process, such as
# `test-server`, `slang-unit-test`, and `slangi`. This `slang-test` reports a test that
# runs under `slangi` as ignored, and it cannot run a test that needs one of the others.
#
if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANG_RHI)
    slang_add_target(
        ${slang_SOURCE_DIR}/tools/slang-test
        EXECUTABLE
        TARGET_NAME slang-test-remastered
        OUTPUT_NAME slang-test
        OUTPUT_DIR remastered
        ${slang_test_build_args}
        LINK_WITH_PRIVATE ${slang_test_link_libraries} slang-remastered
        FOLDER remastered
    )
endif()

#
# The libraries that the programs of the remastered library load at run time
#
# A compiler library loads two libraries of the build by name when it first needs them:
# `slang-glslang`, which validates and disassembles SPIR-V, and `slang-llvm`, which holds
# the LLVM back end and FileCheck. These are its downstream libraries. The legacy library
# finds them in its own directory. A program in the `remastered` directory would instead
# load whichever library of that name the system finds elsewhere, such as one that an
# installed SDK put on the search path, or none at all.
#
# `slang-test` loads two more libraries of the build by name, in order to run a test that
# renders or computes with a graphics API: the library of the `render-test` target, which
# holds the program that runs such a test, and `platform`, which that library uses. The
# library of `render-test` loads the compiler library by its file name, so a copy of it
# in the `remastered` directory loads the remastered library, and a test that it runs
# compiles its shaders with that library.
#
# We therefore copy those libraries of the build into the `remastered` directory, with a
# target for each of the two groups:
#
# - `slang-remastered-downstream-libraries` copies the downstream libraries, and each
#   program in the directory that links the remastered library depends on it. The two
#   dump tools link no compiler library, so they load none of the libraries.
# - `slang-remastered-test-libraries` copies the two libraries that only `slang-test`
#   loads, and only the `slang-test` of the remastered library depends on it. The
#   `render-test` target links the legacy library, so a build of that `slang-test` builds
#   the legacy library as well, and a build of the `slangc` of the remastered library
#   does not.
#

# `slang_remastered_copy_runtime_libraries(<copy_target> <library>...)` adds the target
# `<copy_target>`, which copies the file of each `<library>` into the directory in which
# a program in the `remastered` directory looks for the libraries that it loads at run
# time. The target copies a library only when the build has it as a library that a
# program loads at run time: a build can lack one of the libraries, and it can make
# `platform` a static library, which `render-test` then holds.
function(slang_remastered_copy_runtime_libraries copy_target)
    # `module_subdir` is the subdirectory of an output directory in which a program looks
    # for the libraries that it loads at run time.
    set(runtime_library_dir
        ${slang_BINARY_DIR}/remastered/$<CONFIG>/${module_subdir}
    )
    add_custom_target(
        ${copy_target}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${runtime_library_dir}
        VERBATIM
    )
    set_target_properties(${copy_target} PROPERTIES FOLDER remastered)

    foreach(runtime_library ${ARGN})
        if(NOT TARGET ${runtime_library})
            continue()
        endif()
        get_target_property(runtime_library_type ${runtime_library} TYPE)
        if(runtime_library_type STREQUAL "STATIC_LIBRARY")
            continue()
        endif()

        # A `slang-llvm` that the build fetched is an imported target, whose location
        # holds the `$<CONFIG>` generator expression. `$<TARGET_FILE:...>` gives such a
        # location with the expression left as it is, which names no file. We read the
        # location itself, so that CMake evaluates the expression as part of the command
        # that copies the file.
        get_target_property(
            runtime_library_is_imported
            ${runtime_library}
            IMPORTED
        )
        if(runtime_library_is_imported)
            get_target_property(
                runtime_library_file
                ${runtime_library}
                IMPORTED_LOCATION
            )
        else()
            set(runtime_library_file $<TARGET_FILE:${runtime_library}>)
        endif()

        add_custom_command(
            TARGET ${copy_target}
            POST_BUILD
            COMMAND
                ${CMAKE_COMMAND} -E copy_if_different ${runtime_library_file}
                ${runtime_library_dir}
            VERBATIM
        )
        add_dependencies(${copy_target} ${runtime_library})
    endforeach()
endfunction()

slang_remastered_copy_runtime_libraries(
    slang-remastered-downstream-libraries
    slang-glslang
    slang-llvm
)
slang_remastered_copy_runtime_libraries(
    slang-remastered-test-libraries
    render-test
    platform
)
foreach(remastered_program slangc-remastered slang-test-remastered)
    if(TARGET ${remastered_program})
        add_dependencies(
            ${remastered_program}
            slang-remastered-downstream-libraries
        )
    endif()
endforeach()
if(TARGET slang-test-remastered)
    add_dependencies(slang-test-remastered slang-remastered-test-libraries)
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
# hold text templates, so the executable also links
# `slang-remastered-front-end-unit-test-fiddle-output`, the target that stands for the
# files that `slang-fiddle` generates from them.
#
# `slang_remastered_front_end_allowed_paths` lets the front end refer to the
# `DiagnosticInfo` object of a diagnostic, and `source/slang/slang-diagnostic-infos.cpp`
# defines those objects. Each compiler library has the definitions, and the executable
# links neither compiler library, so we compile that file into the executable as well.
# That file includes code that the build generates, so the executable links
# `slang-fiddle-output` too.
#
if(SLANG_ENABLE_TESTS AND SLANG_ENABLE_SLANG_RHI)
    add_fiddle_output_target(
        slang-remastered-front-end-unit-test-fiddle-output
        front-end-unit-test
    )
    slang_add_target(
        front-end-unit-test
        EXECUTABLE
        TARGET_NAME slang-remastered-front-end-unit-test
        LINK_WITH_PRIVATE
            core
            unit-test
            slang-remastered-front-end
            slang-fiddle-output
            slang-remastered-front-end-unit-test-fiddle-output
        FOLDER remastered
    )
    target_sources(
        slang-remastered-front-end-unit-test
        PRIVATE ${slang_SOURCE_DIR}/source/slang/slang-diagnostic-infos.cpp
    )
endif()

# The unit tests have a list of the headers that their files may include, as the front
# end has, and `slang-remastered.md` says why. A file of the unit tests may include what a
# file of the front end may include, and the entries below.
#
set(slang_remastered_front_end_unit_test_allowed_paths
    ${slang_remastered_front_end_allowed_paths}
    # The headers of the front end, which declare what the unit tests test
    source/slang-remastered/front-end
    # The macros with which a file defines a unit test
    tools/unit-test/slang-unit-test.h
)

#
# What the tools share
#
# `slang-remastered-tool-support` holds what the dump tool and the IR dump tool share:
# the reading of a source file, the search for the source files that a path stands for,
# and the writing of what a mode shows.
# `tool-support/slang-remastered-tool-support.h` describes it.
#
slang_add_target(
    tool-support
    STATIC
    TARGET_NAME slang-remastered-tool-support
    LINK_WITH_PRIVATE core slang-remastered-front-end
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

#
# The dump tool
#
# `slang-remastered-dump` shows what the front end makes of a source file, and
# `front-end-dump/slang-remastered-dump-main.cpp` describes its modes. It links the front end
# statically, and neither compiler library, as the executable of the unit tests does, so
# it compiles `source/slang/slang-diagnostic-infos.cpp` for the same reason.
#
slang_add_target(
    front-end-dump
    EXECUTABLE
    TARGET_NAME slang-remastered-dump
    OUTPUT_DIR remastered
    LINK_WITH_PRIVATE
        core
        slang-remastered-tool-support
        slang-remastered-front-end
        slang-fiddle-output
    FOLDER remastered
)
target_sources(
    slang-remastered-dump
    PRIVATE ${slang_SOURCE_DIR}/source/slang/slang-diagnostic-infos.cpp
)

#
# Lowering
#
# `slang-remastered-lowering` turns a checked module into IR, as
# `lowering/lowering.md` describes. It is a target of its own, and no part of the target
# of the front end, because it includes the headers of the IR, which belong to the
# compiler's common objects. We therefore compile it with the arguments of the common
# objects, as we compile the shim.
#
slang_add_target(
    lowering
    OBJECT
    TARGET_NAME slang-remastered-lowering
    ${slang_build_args}
    ${slang_link_args}
    LINK_WITH_PRIVATE slang-remastered-front-end
    EXCLUDE_FROM_ALL
    FOLDER remastered
)

#
# The IR dump tool
#
# `slang-remastered-ir-dump` shows the IR that lowering makes of a source file, and
# `ir-dump/slang-remastered-ir-dump-main.cpp` describes its modes. The IR is part of the
# compiler's common objects, so the tool links what the remastered library links. It
# links the objects themselves, and not the remastered library,
# because the remastered library exports only the functions of the compiler's API. It is
# compiled with the arguments of the common objects, so that it declares the functions
# of the API as the objects that it links define them.
#
slang_add_target(
    ir-dump
    EXECUTABLE
    TARGET_NAME slang-remastered-ir-dump
    OUTPUT_DIR remastered
    ${slang_build_args}
    ${slang_link_args}
    LINK_WITH_PRIVATE
        slang-common-objects
        slang-remastered-shim
        slang-remastered-lowering
        slang-remastered-tool-support
        slang-remastered-front-end
        slang-no-embedded-core-module
        slang-no-embedded-core-module-source
    FOLDER remastered
)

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

# The test `slang-remastered-lexer-reproduces-source-files` runs the dump tool on every
# `.slang` file under `tests` and under `source`. It checks that the lexer finishes on
# each of those files without a failed assertion, and that the token list of each file
# holds every byte of the text of the file. Most of those files are written in the legacy
# language, so the test does not check that the lexer reports no error.
#
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-lexer-reproduces-source-files
        COMMAND
            slang-remastered-dump -check-lexer ${slang_SOURCE_DIR}/tests
            ${slang_SOURCE_DIR}/source
    )
endif()

# The test `slang-remastered-parser-covers-source-files` runs the dump tool on every
# `.slang` file under `tests/` and `source/`. It checks that the parser finishes on each
# of those files without a failed assertion, and that the syntax tree of each file has
# the properties that `verifySyntaxTree` checks. The test ignores the diagnostics of the
# parser, because most of those files are written in the legacy language.
#
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-parser-covers-source-files
        COMMAND
            slang-remastered-dump -check-parser ${slang_SOURCE_DIR}/tests
            ${slang_SOURCE_DIR}/source
    )
endif()

# The test `slang-remastered-checker-covers-source-files` runs the dump tool on every
# `.slang` file under `tests/` and `source/`. It checks that the collection, the
# validation and the checking of declarations finish on the syntax tree of each of those
# files without a failed assertion, and that the declarations of each file and the facts
# about them have the properties that `verifyDeclarations` and `verifyAnalyses` check.
# The test ignores every diagnostic, because most of those files are written in the
# legacy language.
#
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-checker-covers-source-files
        COMMAND
            slang-remastered-dump -check-hir ${slang_SOURCE_DIR}/tests
            ${slang_SOURCE_DIR}/source
    )
endif()

# The test `slang-remastered-lowering-matches-expected-ir` runs the IR dump tool on the
# source files of `tests/lowering`. It checks that the IR that lowering makes of each
# file that has an expected file beside it is the IR of that file, as
# `lowering/lowering.md` describes.
#
# The test `slang-remastered-lowering-covers-source-files` runs the tool on every
# `.slang` file under `tests/` and `source/`. It checks that lowering finishes on each
# module that the checker reports no error for, without a failed assertion, and that
# the IR of each module that lowering reports no error for is valid, as
# `validateIRModule` checks it.
#
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-lowering-matches-expected-ir
        COMMAND
            slang-remastered-ir-dump -test-ir
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/lowering
    )
    add_test(
        NAME slang-remastered-lowering-covers-source-files
        COMMAND
            slang-remastered-ir-dump -check-ir ${slang_SOURCE_DIR}/tests
            ${slang_SOURCE_DIR}/source
    )
endif()

# The test `slang-remastered-front-end-unit-test` runs the executable of the same name,
# which exits with code 0 when it has run at least one unit test and none has failed.
if(TARGET slang-remastered-front-end-unit-test)
    add_test(
        NAME slang-remastered-front-end-unit-test
        COMMAND slang-remastered-front-end-unit-test
    )
endif()

# The test `slang-remastered-fiddle-rejects-macro` checks that `slang-fiddle` reports an
# error for a file that invokes the `FIDDLE()` macro when it runs with the options in
# `fiddle_mode_options`. `tools/slang-unit-test/unit-test-fiddle-templates-only.cpp` tests
# `--templates-only` itself, and this test checks that the variable holds that option.
#
# The test runs the tool in `tests`, where the name `invokes-fiddle-macro.h` alone is the
# path of the input file, so the command needs no `-i`. The tool exits with code 1 for
# every error, and a run without `--templates-only` reports other errors for the file, so
# the test checks that code and the text of the error.
#
# The tool writes no file when it reports an error. The test still names an output
# directory, which no target includes from, so that a defect through which the tool
# accepted the file could not put a file into `tests` or among the generated files.
if(SLANG_ENABLE_TESTS)
    add_test(
        NAME slang-remastered-fiddle-rejects-macro
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=1
            "-DEXPECTED_OUTPUT_REGEX=the name 'FIDDLE' may appear in an input file only"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slang-fiddle> ${fiddle_mode_options} -o
            ${CMAKE_CURRENT_BINARY_DIR}/fiddle-rejects-macro/
            invokes-fiddle-macro.h
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )
endif()

# The tests below run `extras/check-remastered-front-end-uses.py`, or the tests of that
# script. They need a Python interpreter of at least the version that the documentation of
# the script gives, which `minimum_python_version` holds. Nothing else in the build has
# that need, so the tests exist only where CMake finds such an interpreter, and CMake
# warns where it finds none. The two tests that run the script for the unit tests also
# take include directories from the target of the unit tests, which not every build has.
#
set(minimum_python_version 3.9)
if(SLANG_ENABLE_TESTS)
    find_package(Python3 ${minimum_python_version} COMPONENTS Interpreter)
    if(NOT Python3_Interpreter_FOUND)
        message(
            WARNING
            "No Python interpreter of version ${minimum_python_version} or later was found, so CTest will not run the checks of what the remastered front end uses."
        )
    endif()
endif()

if(SLANG_ENABLE_TESTS AND Python3_Interpreter_FOUND)
    set(check_script
        ${slang_SOURCE_DIR}/extras/check-remastered-front-end-uses.py
    )

    # `repository_root_regex` and `build_directory_regex` are regular expressions that match
    # the paths of the root of the repository and of the build directory literally, written
    # so that a generator expression can hold them. The filters below select include
    # directories with them. We make each one from its path in two steps. First we put a
    # backslash before every character that a regular expression would read as an operator.
    #
    set(regex_operator_regex "[][+.*()^$?|\\]")
    string(
        REGEX REPLACE
        "(${regex_operator_regex})"
        "\\\\\\1"
        repository_root_regex
        "${slang_SOURCE_DIR}"
    )
    string(
        REGEX REPLACE
        "(${regex_operator_regex})"
        "\\\\\\1"
        build_directory_regex
        "${slang_BINARY_DIR}"
    )

    # Then we write a `>` and a comma, which a generator expression would read as its own
    # syntax, as the generator expressions that stand for them. The `>` comes first,
    # because the expression for a comma holds one.
    #
    foreach(regex_variable repository_root_regex build_directory_regex)
        string(
            REPLACE
            ">"
            "$<ANGLE-R>"
            ${regex_variable}
            "${${regex_variable}}"
        )
        string(REPLACE "," "$<COMMA>" ${regex_variable} "${${regex_variable}}")
    endforeach()

    # The script takes a header to be in the source tree when it finds the header in one of
    # the include directories that it is given. The tests
    # `slang-remastered-front-end-passes-check-of-uses` and
    # `slang-remastered-front-end-unit-test-passes-check-of-uses` therefore each give it
    # the include directories of the target that compiles the checked files, and of those
    # only the directories that are in the source tree: at or under the root of the
    # repository, and not at or under the build directory. The documentation of the script
    # asks its caller for every include directory of the build. The tests leave the others
    # out on purpose, because the script would take a header that it found in one of them
    # to be in the source tree. That choice has four consequences:
    #
    # - The script does not report an include of a file that the build writes under the
    #   build directory, because a source file includes such a file by a path from an
    #   include directory under that directory. The file that `slang-fiddle` generates for a
    #   source file of the front end is such a file. A generated file that the repository
    #   holds, under `generated/source`, is a file of the source tree like any other.
    # - The script does not report an include of a header of a library that the build takes
    #   from the system. It reports the same include where the build takes the library from
    #   `external`, unless the header is an allowed header.
    # - The script searches the directories in the order of the target property that holds
    #   them. The compiler searches a directory that a target marks `SYSTEM` after the
    #   others, so the script and the compiler can take one path to name two files, when
    #   two of the directories hold a file at that path.
    # - A build directory that is the root of the repository leaves the script no
    #   directory, and the script then refuses its command line. Every preset of
    #   `CMakePresets.json` puts the build directory under the root.
    #
    # For each of the two targets, `<target>_source_tree_include_directories` holds a
    # generator expression for those include directories. The first filter keeps the
    # directories at or under the root of the repository, which also leaves out the empty
    # entries that the property can hold. The second filter leaves out the directories at
    # or under the build directory.
    #
    foreach(
        target
        slang-remastered-front-end
        slang-remastered-front-end-unit-test
    )
        set(include_directories
            "$<TARGET_PROPERTY:${target},INCLUDE_DIRECTORIES>"
        )
        set(directories_in_repository
            "$<FILTER:${include_directories},INCLUDE,^${repository_root_regex}(/|$)>"
        )
        set(${target}_source_tree_include_directories
            "$<FILTER:${directories_in_repository},EXCLUDE,^${build_directory_regex}(/|$)>"
        )
    endforeach()

    # The test `slang-remastered-front-end-passes-check-of-uses` runs the script on the
    # files of the front end, with both rules of the script. `front-end/front-end.md` says
    # what the test checks, and what a pass of it does not show.
    #
    add_test(
        NAME slang-remastered-front-end-passes-check-of-uses
        COMMAND
            ${Python3_EXECUTABLE} ${check_script} --checked-directory
            ${CMAKE_CURRENT_SOURCE_DIR}/front-end --include-directories
            "${slang-remastered-front-end_source_tree_include_directories}"
            --allowed-paths ${slang_remastered_front_end_allowed_paths}
            --imported-names-headers
            ${CMAKE_CURRENT_SOURCE_DIR}/front-end/slang-remastered-imported-core-names.h
            ${CMAKE_CURRENT_SOURCE_DIR}/front-end/slang-remastered-imported-source-loc-names.h
            ${CMAKE_CURRENT_SOURCE_DIR}/front-end/slang-remastered-imported-diagnostic-names.h
        COMMAND_EXPAND_LISTS
    )

    # The test `slang-remastered-front-end-unit-test-passes-check-of-uses` runs the script
    # on the files of the unit tests, with the list of the headers that those files may
    # include. The unit tests are not part of the front end, so the test gives the script
    # no imported-names header, and a file of the unit tests may hold the text `Slang::`.
    #
    if(TARGET slang-remastered-front-end-unit-test)
        add_test(
            NAME slang-remastered-front-end-unit-test-passes-check-of-uses
            COMMAND
                ${Python3_EXECUTABLE} ${check_script} --checked-directory
                ${CMAKE_CURRENT_SOURCE_DIR}/front-end-unit-test
                --include-directories
                "${slang-remastered-front-end-unit-test_source_tree_include_directories}"
                --allowed-paths
                ${slang_remastered_front_end_unit_test_allowed_paths}
            COMMAND_EXPAND_LISTS
        )
    endif()

    #
    # A test `<target>-passes-check-of-uses` depends on the include directories of its
    # target reaching the script: the script does not report an include of a header that it
    # does not find, whether or not a list allows the header. For each of the two targets, a
    # test `<target>-check-of-uses-reports-unlisted-header` checks that for one include
    # directory, `source`. The test runs the script with the include directories and the
    # list of the test `<target>-passes-check-of-uses`, on a directory whose one file
    # includes a header of `source/compiler-core` that neither list allows. It checks that
    # the script reports that include, and that the script exits with code 1, with which the
    # script reports a file that breaks a rule. No test checks the other include
    # directories.
    #

    add_test(
        NAME slang-remastered-front-end-check-of-uses-reports-unlisted-header
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=1
            "-DEXPECTED_OUTPUT_REGEX=includes `source/compiler-core/slang-lexer\\.h`, which is neither a checked file nor an allowed header"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            ${Python3_EXECUTABLE} ${check_script} --checked-directory
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/includes-unlisted-header
            --include-directories
            "${slang-remastered-front-end_source_tree_include_directories}"
            --allowed-paths ${slang_remastered_front_end_allowed_paths}
        COMMAND_EXPAND_LISTS
    )

    if(TARGET slang-remastered-front-end-unit-test)
        add_test(
            NAME
                slang-remastered-front-end-unit-test-check-of-uses-reports-unlisted-header
            COMMAND
                ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=1
                "-DEXPECTED_OUTPUT_REGEX=includes `source/compiler-core/slang-lexer\\.h`, which is neither a checked file nor an allowed header"
                -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
                ${Python3_EXECUTABLE} ${check_script} --checked-directory
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/includes-unlisted-header
                --include-directories
                "${slang-remastered-front-end-unit-test_source_tree_include_directories}"
                --allowed-paths
                ${slang_remastered_front_end_unit_test_allowed_paths}
            COMMAND_EXPAND_LISTS
        )
    endif()

    # The test `check-remastered-front-end-uses-script-tests` runs the tests of the script.
    add_test(
        NAME check-remastered-front-end-uses-script-tests
        COMMAND
            ${Python3_EXECUTABLE}
            ${slang_SOURCE_DIR}/extras/tests/test-check-remastered-front-end-uses.py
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

    # The test `slangc-remastered-reports-unsupported-entry-points` checks that the same
    # `slangc` reports each entry point of a source file that the shim cannot describe to
    # the rest of the compiler, in the order of the declarations, and exits with code 2,
    # which is the code of a compilation that reported an error.
    add_test(
        NAME slangc-remastered-reports-unsupported-entry-points
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=2
            "-DEXPECTED_OUTPUT_REGEX=an entry point without a 'shader' attribute.*an entry point of the 'geometry' stage or of the 'mesh' stage.*a parameter of an entry point with another passing mode than 'in'.*a type that is neither a type of the core module nor a struct in the type of a parameter of an entry point.*a parameter of a compute entry point that has neither the rate 'Uniform' nor a 'SystemValue' attribute.*a parameter of a compute entry point that has neither the rate 'Uniform' nor a 'SystemValue' attribute.*a parameter of an entry point whose type holds a buffer or a parameter group, without the rate 'Uniform'.*a parameter of an entry point that has both the rate 'Uniform' and a 'SystemValue' attribute.*an entry point with generic parameters"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slangc-remastered>
            ${slang_SOURCE_DIR}/source/slang-remastered/tests/shim/unsupported-entry-points.slang
            -target spirv-asm
    )

    # The test `slangc-remastered-reports-unsupported-program-parameter` checks that the
    # same `slangc` reports each program parameter of a source file whose type the shim
    # cannot describe to the rest of the compiler, with the part of the type that it
    # cannot describe, in the order of the program parameters, and exits with code 2.
    add_test(
        NAME slangc-remastered-reports-unsupported-program-parameter
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=2
            "-DEXPECTED_OUTPUT_REGEX=a struct with generic parameters in the type of a program parameter.*a struct with a field whose type leads back to the struct in the type of a program parameter.*a type that is neither a type of the core module nor a struct in the type of a program parameter.*a vector whose elements are no scalars in the type of a program parameter"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slangc-remastered>
            ${slang_SOURCE_DIR}/source/slang-remastered/tests/shim/unsupported-program-parameter.slang
            -target spirv-asm
    )

    # The test `slangc-remastered-reports-specialization-argument` checks that the same
    # `slangc` reports a specialization argument for an entry point, and names it in the
    # report, which has no location in the source code.
    add_test(
        NAME slangc-remastered-reports-specialization-argument
        COMMAND
            ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=2
            "-DEXPECTED_OUTPUT_REGEX=the 'remastered' front end does not support a specialization argument for an entry point yet"
            -P ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
            $<TARGET_FILE:slangc-remastered>
            ${slang_SOURCE_DIR}/tests/remastered/compute-entry-point.slang
            -target spirv-asm -entry computeMain -stage compute -specialize Int
    )

    # The test `slangc-remastered-compiles-source` checks that the same `slangc` compiles a
    # source file to SPIR-V: it exits with code 0, and the disassembly that it prints
    # declares the compute entry point of the file. `slang-glslang` disassembles the
    # SPIR-V, so only a build that has that library has the test.
    if(TARGET slang-glslang)
        add_test(
            NAME slangc-remastered-compiles-source
            COMMAND
                ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=0
                "-DEXPECTED_OUTPUT_REGEX=OpEntryPoint GLCompute %computeMain" -P
                ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
                $<TARGET_FILE:slangc-remastered>
                ${slang_SOURCE_DIR}/tests/remastered/compute-entry-point.slang
                -target spirv-asm -entry computeMain -stage compute
        )

        # The test `slangc-remastered-compiles-program-parameter` checks that the same
        # `slangc` compiles a source file with a program parameter to SPIR-V without a
        # warning: the option makes an error of every warning, the command exits with
        # code 0, and the disassembly that it prints declares the entry point of the file.
        add_test(
            NAME slangc-remastered-compiles-program-parameter
            COMMAND
                ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=0
                "-DEXPECTED_OUTPUT_REGEX=OpEntryPoint GLCompute %computeMain" -P
                ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
                $<TARGET_FILE:slangc-remastered>
                ${slang_SOURCE_DIR}/source/slang-remastered/tests/shim/program-parameter.slang
                -target spirv-asm -warnings-as-errors all
        )

        # The test `slangc-remastered-compiles-core-type-parameters` checks in the same way
        # that the same `slangc` compiles, to SPIR-V and without a warning, a source file
        # with program parameters of the parameter group types and of the byte address
        # buffer types, and with variables with a storage rate.
        add_test(
            NAME slangc-remastered-compiles-core-type-parameters
            COMMAND
                ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=0
                "-DEXPECTED_OUTPUT_REGEX=OpEntryPoint GLCompute %computeMain" -P
                ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
                $<TARGET_FILE:slangc-remastered>
                ${slang_SOURCE_DIR}/source/slang-remastered/tests/shim/core-type-parameters.slang
                -target spirv-asm -warnings-as-errors all
        )
    endif()
endif()
