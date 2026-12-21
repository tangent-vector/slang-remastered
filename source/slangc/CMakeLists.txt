if(TARGET slang-glsl-module)
    set(SLANG_GLSL_MODULE_DEPENDENCY REQUIRES slang-glsl-module)
else()
    set(SLANG_GLSL_MODULE_DEPENDENCY)
endif()

if(TARGET generate_core_module_cache)
    set(SLANG_CORE_MODULE_CACHE_DEPENDENCY REQUIRES generate_core_module_cache)
else()
    set(SLANG_CORE_MODULE_CACHE_DEPENDENCY)
endif()

if(SLANG_ENABLE_SLANGC)
    # The arguments with which the sources in this directory are built into a `slangc`,
    # whichever library that `slangc` links. A directory that the top-level `CMakeLists.txt`
    # adds after this one can build another `slangc` with them.
    set(slangc_build_args
        USE_FEWER_WARNINGS
        DEBUG_DIR
        ${slang_SOURCE_DIR}
        PRECOMPILE_HEADERS
        ${slang_SOURCE_DIR}/source/core/slang-basic.h
    )
    set(slangc_build_args ${slangc_build_args} PARENT_SCOPE)

    slang_add_target(
        .
        EXECUTABLE
        ${slangc_build_args}
        LINK_WITH_PRIVATE
            core
            slang
            Threads::Threads
            ${SLANG_GLSL_MODULE_DEPENDENCY}
            ${SLANG_CORE_MODULE_CACHE_DEPENDENCY}
        INSTALL
        EXPORT_SET_NAME SlangTargets
    )

    # This test checks that the `slangc` target above reports the legacy front end, which
    # shows that it loads the legacy library. The build also produces a library with the
    # same file name and a different front end, in another directory, and the test guards
    # against a `slangc` that loads that library.
    #
    # The test runs under CTest, because `slang-test` runs `slangc` through a driver of its
    # own, which does not implement the `-print-front-end` option. The command
    # `ctest --test-dir build/source/slangc -C <config>` runs the test.
    #
    # The top-level `CMakeLists.txt` does not enable testing for the whole build, so this
    # directory enables it for its own test.
    if(SLANG_ENABLE_TESTS)
        enable_testing()
        add_test(
            NAME slangc-reports-legacy-front-end
            COMMAND
                ${CMAKE_COMMAND} -DEXPECTED_EXIT_CODE=0
                -DEXPECTED_OUTPUT_REGEX=^legacy$ -P
                ${slang_SOURCE_DIR}/cmake/CheckCommandResult.cmake --
                $<TARGET_FILE:slangc> -print-front-end
        )
    endif()
endif()
