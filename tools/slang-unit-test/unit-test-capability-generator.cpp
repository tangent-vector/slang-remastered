// unit-test-capability-generator.cpp

#include "core/slang-io.h"
#include "core/slang-process-util.h"
#include "generator-path.h"
#include "temporary-directory.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

static SlangResult _runGenerator(
    const String& generatorPath,
    const String& inputPath,
    const String& targetDir,
    ExecuteResult& outResult)
{
    CommandLine cmdLine;
    cmdLine.setExecutableLocation(
        ExecutableLocation(ExecutableLocation::Type::Path, generatorPath));
    cmdLine.addArg(inputPath);
    cmdLine.addArg("--target-directory");
    cmdLine.addArg(targetDir);
    return ProcessUtil::execute(cmdLine, outResult);
}

static bool _anyOutputWritten(const String& targetDir)
{
    static const char* const kOutputs[] = {
        "slang-generated-capability-defs.h",
        "slang-generated-capability-defs-impl.h",
        "slang-lookup-capability-defs.cpp",
    };
    for (auto name : kOutputs)
    {
        if (File::exists(Path::combine(targetDir, name)))
            return true;
    }
    return false;
}

static bool _contains(const String& text, const char* expected)
{
    return text.getUnownedSlice().indexOf(UnownedStringSlice(expected)) >= 0;
}

SLANG_UNIT_TEST(CapabilityGeneratorFailsOnError, NoRenderApi)
{
    const String generatorPath =
        SlangUnitTest::getGeneratorPathOrIgnoreTest(unitTestContext, "slang-capability-generator");

    // The `.capdef` files go into a directory of their own, so that an output
    // file in `targetDir` can only be there because the generator wrote it to
    // its target directory.
    //
    SlangUnitTest::TemporaryDirectory inputDir("capgen-test");
    SlangUnitTest::TemporaryDirectory targetDir("capgen-test");

    // An internal `_foo` atom with no public `foo` pair triggers error 20007
    // (missingExternalInternalAtomPair).
    {
        const String invalidPath = Path::combine(inputDir.getPath(), "invalid.capdef");
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(
            File::writeAllText(invalidPath, "abstract stage;\ndef _foo : stage;\n")));

        ExecuteResult result;
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(
            _runGenerator(generatorPath, invalidPath, targetDir.getPath(), result)));

        if (result.resultCode == 0)
            getTestReporter()->message(TestMessageType::Info, result.standardError.getBuffer());
        SLANG_CHECK_MSG(_contains(result.standardError, "20007"), "expected diagnostic 20007");
        SLANG_CHECK_MSG(result.resultCode != 0, "generator must exit nonzero on a capdef error");
        SLANG_CHECK_MSG(
            !_anyOutputWritten(targetDir.getPath()),
            "generator must not write outputs on error");
    }

    // Control: a valid capdef still succeeds and writes its outputs, confirming the guard keys on
    // errors only and does not reject clean input.
    {
        const String validPath = Path::combine(inputDir.getPath(), "valid.capdef");
        SLANG_CHECK_ABORT(SLANG_SUCCEEDED(File::writeAllText(
            validPath,
            "abstract stage;\ndef _bar : stage;\n/// A documented public atom.\nalias bar = "
            "_bar;\n")));

        ExecuteResult result;
        SLANG_CHECK_ABORT(
            SLANG_SUCCEEDED(_runGenerator(generatorPath, validPath, targetDir.getPath(), result)));

        if (result.resultCode != 0)
            getTestReporter()->message(TestMessageType::Info, result.standardError.getBuffer());
        SLANG_CHECK_MSG(result.resultCode == 0, "generator must succeed on a valid capdef");
        SLANG_CHECK_MSG(
            _anyOutputWritten(targetDir.getPath()),
            "generator must write outputs on success");
    }
}
