
#include "slang-test-tool-util.h"

#include "slang-com-helper.h"
#include "slang-io.h"
#include "slang-string-util.h"

namespace Slang
{

/* static */ ToolReturnCode TestToolUtil::getReturnCode(SlangResult res)
{
    switch (res)
    {
    case SLANG_OK:
        return ToolReturnCode::Success;
    case SLANG_E_ABORT:
        return ToolReturnCode::InternalCompilerError;
    case SLANG_E_INTERNAL_FAIL:
        return ToolReturnCode::CompilationFailed;
    case SLANG_FAIL:
        return ToolReturnCode::Failed;
    case SLANG_E_NOT_AVAILABLE:
        return ToolReturnCode::Ignored;
    default:
        {
            return (SLANG_SUCCEEDED(res)) ? ToolReturnCode::Success : ToolReturnCode::Failed;
        }
    }
}

/* static */ ToolReturnCode TestToolUtil::getReturnCodeFromInt(int code)
{
    if (code >= int(ToolReturnCodeSpan::First) && code <= int(ToolReturnCodeSpan::Last))
    {
        return ToolReturnCode(code);
    }
    else
    {
        SLANG_ASSERT(!"Invalid integral code");
        return ToolReturnCode::Failed;
    }
}

/* static */ bool TestToolUtil::hasDeferredCoreModule(Index argc, const char* const* argv)
{
    for (Index i = 0; i < argc; ++i)
    {
        UnownedStringSlice option(argv[i]);
        if (option == "-load-core-module" || option == "-compile-core-module")
        {
            return true;
        }
    }
    return false;
}

// Gets the canonical path for exePath, falling back to the operating system's executable path
// when exePath is just a bare command name. This happens when invoked via PATH on Linux, and also
// when a Windows .exe is launched directly through WSL interop.
static SlangResult _getCanonicalOrExecutablePath(const char* exePath, String& outPath)
{
    if (exePath && Path::hasPath(UnownedStringSlice(exePath)) &&
        SLANG_SUCCEEDED(Path::getCanonical(exePath, outPath)) && File::exists(outPath))
    {
        // argv[0] already contains enough path information to resolve directly.
        // Examples:
        // - "./build/Debug/bin/slang-test" on Linux.
        // - ".\\build\\Debug\\bin\\slang-test.exe" from cmd.exe.
        // - "D:\\repo\\build\\Debug\\bin\\slang-test.exe".
        return SLANG_OK;
    }

    // argv[0] is missing, only a file name, or could not be canonicalized. Ask the OS for the
    // actual executable path instead.
    // Examples:
    // - "slang-test" when invoked via PATH on Linux.
    // - "slang-test.exe" when WSL interop strips path information from argv[0]
    //   (e.g., the user invoked it from WSL with the bin dir on PATH).
    // - A stale symlink or otherwise non-resolvable path-like argv[0].
    outPath = Path::getExecutablePath();
    if (outPath.getLength() == 0)
    {
        return SLANG_FAIL;
    }
    return SLANG_OK;
}

/* static */ SlangResult TestToolUtil::getExeDirectoryPath(
    const char* exePath,
    String& outExeDirectoryPath)
{
    String canonicalPath;
    SLANG_RETURN_ON_FAIL(_getCanonicalOrExecutablePath(exePath, canonicalPath));
    outExeDirectoryPath = Path::getParentDirectory(canonicalPath);
    return SLANG_OK;
}

/* static */ SlangResult TestToolUtil::getDllDirectoryPath(
    const char* exePath,
    String& outDllDirectoryPath)
{
    String canonicalPath;
    SLANG_RETURN_ON_FAIL(_getCanonicalOrExecutablePath(exePath, canonicalPath));
    String binPath = Path::getParentDirectory(canonicalPath);

    // Windows puts the dlls in the same directory as the exe, while on other platforms they are in
    // a 'lib' directory
#ifdef _WIN32
    outDllDirectoryPath = binPath;
#else
    String binaryRootPath = Path::getParentDirectory(binPath);
    outDllDirectoryPath = Path::combine(binaryRootPath, "lib");
#endif
    return SLANG_OK;
}


/// Largest subtest index `getSubtestIndex` will report. Anything above this is
/// rejected rather than wrapped, so the accumulation below stays in range.
static const int kMaxSubtestIndex = 0x7fffffff;

/* static */ int TestToolUtil::getSubtestIndex(const String& entry, const String& filePath)
{
    if (entry.getLength() <= filePath.getLength() || !entry.startsWith(filePath))
        return -1;

    auto suffix = entry.getUnownedSlice().tail(filePath.getLength());
    if (suffix.getLength() < 2 || suffix[0] != '.')
        return -1;

    // Check all remaining chars are digits, accumulating the index as we go.
    //
    // The bound check is not defensive padding: `index * 10 + digit` is signed
    // arithmetic, so a suffix of enough digits would overflow `int` and be
    // undefined behaviour rather than merely producing a large number. An entry
    // that names a subtest beyond `INT_MAX` cannot correspond to a real subtest
    // anyway, so it is rejected the same way a non-numeric suffix is: the caller
    // then treats the entry as a plain path prefix, which is the reading that
    // cannot silently select the wrong test.
    int index = 0;
    for (Index i = 1; i < suffix.getLength(); i++)
    {
        char c = suffix[i];
        if (c < '0' || c > '9')
            return -1;
        const int digit = c - '0';
        if (index > (kMaxSubtestIndex - digit) / 10)
            return -1;
        index = index * 10 + digit;
    }

    return index;
}

/* static */ bool TestToolUtil::entryMatchesSubtest(
    const String& entry,
    const String& filePath,
    const String& outputStem,
    Index subTestIndex)
{
    const int entrySubtest = getSubtestIndex(entry, filePath);
    if (entrySubtest >= 0)
    {
        if (entrySubtest == 0 && subTestIndex == 0)
            return true;
        return outputStem == entry;
    }
    return filePath.startsWith(entry);
}

/* static */ bool TestToolUtil::isSubtestExcluded(
    const List<String>& excludePrefixes,
    const List<String>& skipList,
    const String& filePath,
    const String& outputStem,
    Index subTestIndex)
{
    for (const auto* entries : {&excludePrefixes, &skipList})
    {
        for (const auto& entry : *entries)
        {
            if (entryMatchesSubtest(entry, filePath, outputStem, subTestIndex))
                return true;
        }
    }
    return false;
}

} // namespace Slang
