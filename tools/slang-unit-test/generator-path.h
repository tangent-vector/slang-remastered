// generator-path.h
//
// Support for the unit tests that run one of the build's generators.

#pragma once

#include "core/slang-io.h"
#include "core/slang-process.h"
#include "core/slang-string.h"
#include "unit-test/slang-unit-test.h"

namespace SlangUnitTest
{

/// Get the path of one of the build's generators, or mark the current test as ignored.
///
/// A *generator* is a tool that the build runs in order to generate source
/// code, such as `slang-fiddle`. `generatorName` is the name of the
/// generator's executable, without the suffix that the platform gives to
/// executables.
///
/// This function looks for the generator where a build with the default
/// layout writes it. In that layout the generators are in
/// `<build directory>/generators/<config>/bin`, and the test executables
/// are in `<build directory>/<config>/bin`, which is the
/// `executableDirectory` of `context`.
///
/// When no file exists at that path, this function marks the current test
/// as ignored, and aborts it. No file exists at that path in these cases,
/// among others:
///
/// - A build that sets `SLANG_GENERATORS_PATH`, as a cross-compiling build
///   does, takes its generators from the directory that the variable names,
///   and does not build them.
/// - A build that defines `CMAKE_RUNTIME_OUTPUT_DIRECTORY` writes all of its
///   executables to the directory that the variable names.
/// - The test executables were installed, or copied, without the generators.
/// - The build failed to produce the generator. This function cannot tell
///   that case from the others, so the test is ignored in it as well, and
///   does not fail.
///
inline Slang::String getGeneratorPathOrIgnoreTest(
    UnitTestContext* context,
    const char* generatorName)
{
    using namespace Slang;

    // The directory of the test executables is `<build directory>/<config>/bin`,
    // so its parent gives us the name of the configuration, and the parent
    // of that parent is the build directory.
    //
    const String testExecutableDirectory = context->executableDirectory;
    const String buildConfigDirectory = Path::getParentDirectory(testExecutableDirectory);
    const String configName = Path::getFileName(buildConfigDirectory);
    const String buildDirectory = Path::getParentDirectory(buildConfigDirectory);

    const String generatorsConfigDirectory =
        Path::combine(buildDirectory, "generators", configName);
    const String generatorExecutableDirectory = Path::combine(generatorsConfigDirectory, "bin");
    const String generatorPath = Path::combine(
        generatorExecutableDirectory,
        String(generatorName) + String(Process::getExecutableSuffix()));

    // A missing generator is not evidence of a failure, because most of
    // the cases that the documentation comment lists are not failures. We
    // therefore mark the test as ignored. `SLANG_IGNORE_TEST` expands to
    // two statements, so it needs the braces around it.
    //
    if (!File::exists(generatorPath))
    {
        SLANG_IGNORE_TEST;
    }

    return generatorPath;
}

} // namespace SlangUnitTest
