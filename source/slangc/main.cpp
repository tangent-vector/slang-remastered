// main.cpp

#include "core/slang-io.h"
#include "core/slang-test-tool-util.h"
#include "slang.h"
#include "slang/slang-internal.h"

using namespace Slang;


#ifdef _WIN32
#define MAIN slangc_main
#else
#define MAIN main
#endif

/// The command-line option that makes `slangc` treat its standard output as a console, whatever
/// the standard output is.
///
/// When its standard output is a console, `slangc` writes binary code, such as SPIR-V, to the
/// standard output in a form that a person can read: the disassembly of the code when the Slang
/// library has a disassembler for it, and a hex dump otherwise. When its standard output is a
/// pipe or a file, `slangc` writes the bytes of the code to it.
///
/// The option is for a program that tests `slangc`: such a program reads the standard output of
/// `slangc` through a pipe, and checks the readable form of the code. The option is not part of
/// the documented command line of `slangc`, and nothing else should depend on it.
///
/// The option does not change what is compiled, only how `slangc` writes the result to its
/// standard output. `slangc -help` does not list the option.
///
/// `slangc` recognizes the option only as the first argument of its command line. At any other
/// position, the argument goes to the option parser of the Slang library like any other
/// argument. That parser does not know the option: it reports an unknown option, or it takes the
/// argument as the value of the option before it.
///
static const char* const kTreatStdoutAsConsoleOption = "-treat-stdout-as-console";

/// Is `kTreatStdoutAsConsoleOption` the first of the given arguments?
///
/// `args` holds `argCount` arguments, and `argCount` must not be negative.
///
static bool isFirstArgTreatStdoutAsConsoleOption(int argCount, const char* const* args)
{
    SLANG_RELEASE_ASSERT(argCount >= 0);
    if (argCount == 0)
        return false;
    return UnownedStringSlice(args[0]) == kTreatStdoutAsConsoleOption;
}

static SlangResult _compile(SlangCompileRequest* compileRequest, int argc, const char* const* argv)
{
    // Use the stderr writer directly instead of a callback.
    // This allows the API to correctly detect TTY status for -diagnostic-color auto.
    spSetWriter(
        compileRequest,
        SLANG_WRITER_CHANNEL_DIAGNOSTIC,
        StdWriters::getSingleton()->getWriter(SLANG_WRITER_CHANNEL_STD_ERROR));
    spSetCommandLineCompilerMode(compileRequest);

    // `argv` holds the path of the executable, and then the arguments of the command line. The
    // option parser of the Slang library gets those arguments, except for
    // `kTreatStdoutAsConsoleOption`, which the code below removes.
    //
    const char* const* libraryArgs = &argv[1];
    int libraryArgCount = argc - 1;

    // By default, a compile request writes to the standard output through a writer that has the
    // `IsConsole` flag only when the standard output is a console. The Slang library tests that
    // flag when it chooses between the readable form of binary code and the bytes of the code.
    // When the command line starts with `kTreatStdoutAsConsoleOption`, we give the compile
    // request a writer that has the flag whatever the standard output is.
    //
    // We handle the option here, and not in the option parser of the Slang library, so that it
    // does not become one of the options that the library documents for its users. We only look
    // at the first argument, because only that parser knows which of the later arguments are
    // options and which are the values of other options. The parser does not know this option, so
    // we also remove it from the arguments that the parser gets.
    //
    // The tests of the option are the tests of the class `ReadableCodeOnAPipe` in
    // `tools/run-tests/testslangc.py`. Nothing runs them automatically: the section "Unit Tests"
    // of `tools/run-tests/README.md` says how to run them.
    //
    if (isFirstArgTreatStdoutAsConsoleOption(libraryArgCount, libraryArgs))
    {
        // The writer has the `IsUnowned` flag, so that it does not close `stdout` when it is
        // destroyed. The compile request keeps a reference to the writer, so the writer lives as
        // long as the request, and not only until the end of this block.
        //
        RefPtr<FileWriter> stdoutWriterWithConsoleFlag(
            new FileWriter(stdout, WriterFlag::IsUnowned | WriterFlag::IsConsole));
        spSetWriter(compileRequest, SLANG_WRITER_CHANNEL_STD_OUTPUT, stdoutWriterWithConsoleFlag);

        libraryArgs++;
        libraryArgCount--;
    }

    SlangResult res = spProcessCommandLineArguments(compileRequest, libraryArgs, libraryArgCount);
    if (SLANG_FAILED(res))
    {
        // TODO: print usage message
        return res;
    }

    res = SLANG_OK;

#ifndef _DEBUG
    try
#endif
    {
        // Run the compiler (this will produce any diagnostics through
        // SLANG_WRITER_TARGET_TYPE_DIAGNOSTIC).
        res = spCompile(compileRequest);
        // If the compilation failed, then get out of here...
        // Turn into an internal Result -> such that return code can be used to vary result to match
        // previous behavior. `SLANG_E_ABORT` is kept as it is, because it reports an internal
        // compiler error, which has its own return code.
        if (SLANG_FAILED(res) && res != SLANG_E_ABORT)
            res = SLANG_E_INTERNAL_FAIL;
    }
#ifndef _DEBUG
    catch (const Exception& e)
    {
        StdWriters::getOut().print("internal compiler error: %S\n", e.Message.toWString().begin());
        res = SLANG_E_ABORT;
    }
#endif

    return res;
}

static bool shouldEmbedPrelude(const char* const* argv, int argc)
{
    for (int i = 0; i < argc; i++)
    {
        if (UnownedStringSlice(argv[i]) == "-embed-prelude")
            return true;
    }
    return false;
}

/// Print the name of the front end of the compiler library that this `slangc` links, if
/// the command line asks for it.
///
/// The command line asks for the name with the `-print-front-end` option, which can stand
/// anywhere among the arguments. The function then prints to standard output, on a line of
/// its own, the name that `slang_getFrontEndName()` returns, and returns true. Otherwise
/// the function prints nothing and returns false.
///
static bool printFrontEndNameIfRequested(const char* const* argv, int argc)
{
    // We look for the option ourselves, and not through the compiler library's table of
    // options, because an entry of that table needs a value of `CompilerOptionName`, which
    // is part of the public API, and this option only identifies the library. The output of
    // `-help` therefore does not list the option.
    //
    for (int i = 1; i < argc; i++)
    {
        if (UnownedStringSlice(argv[i]) != "-print-front-end")
            continue;

        StdWriters::getOut().print("%s\n", slang_getFrontEndName());
        return true;
    }
    return false;
}

SLANG_TEST_TOOL_API SlangResult innerMain(
    StdWriters* stdWriters,
    slang::IGlobalSession* sharedSession,
    int argc,
    const char* const* argv)
{
    StdWriters::setSingleton(stdWriters);

    // We answer a request for the name of the front end before we create a session, so that
    // the answer depends on nothing but the library. Such a request compiles nothing.
    //
    if (printFrontEndNameIfRequested(argv, argc))
        return SLANG_OK;

    // Assume we will used the shared session
    ComPtr<slang::IGlobalSession> session(sharedSession);

    // The sharedSession always has a pre-loaded core module, is sharedSession is not nullptr.
    // This differed test checks if the command line has an option to setup the core module.
    // If so we *don't* use the sharedSession, and create a new session without the core module just
    // for this compilation.
    if (TestToolUtil::hasDeferredCoreModule(Index(argc - 1), argv + 1))
    {
        SLANG_RETURN_ON_FAIL(
            slang_createGlobalSessionWithoutCoreModule(SLANG_API_VERSION, session.writeRef()));
    }
    else if (!session)
    {
        // Just create the global session in the regular way if there isn't one set
        SlangGlobalSessionDesc desc = {};
        desc.enableGLSL = true;
        Slang::GlobalSessionInternalDesc internalDesc = {};
#ifdef SLANG_BOOTSTRAP
        internalDesc.isBootstrap = true;
#endif
        SLANG_RETURN_ON_FAIL(
            slang_createGlobalSessionImpl(&desc, &internalDesc, session.writeRef()));
    }

    if (!shouldEmbedPrelude(argv, argc))
        TestToolUtil::setSessionDefaultPreludeFromExePath(argv[0], session);

    SlangCompileRequest* compileRequest = spCreateCompileRequest(session);
    compileRequest->addSearchPath(Path::getParentDirectory(Path::getExecutablePath()).getBuffer());
    SlangResult res = _compile(compileRequest, argc, argv);
    // Now that we are done, clean up after ourselves
    spDestroyCompileRequest(compileRequest);

    return res;
}

int MAIN(int argc, char** argv)
{
    auto stdWriters = StdWriters::initDefaultSingleton();
    SlangResult res = innerMain(stdWriters, nullptr, argc, argv);
    slang::shutdown();
    return (int)TestToolUtil::getReturnCode(res);
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
{
    int result = 0;

    {
        // Convert the wide-character Unicode arguments to UTF-8,
        // since that is what Slang expects on the API side.

        List<String> args;
        for (int ii = 0; ii < argc; ++ii)
        {
            String arg = String::fromWString(argv[ii]);
            args.add(arg);
        }

        // argBuffers holds raw pointers into the String buffers owned by args.
        // args must outlive argBuffers.
        List<char const*> argBuffers;
        for (const auto& arg : args)
            argBuffers.add(arg.getBuffer());

        result = MAIN((int)argBuffers.getCount(), (char**)&argBuffers[0]);
    }

#ifdef _MSC_VER
    // _CrtXXX functions are functional only for debug build. The spec says,
    // "When _DEBUG isn't defined, calls to _CrtSetReportMode are removed
    // during preprocessing."
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);

    int memleakDetected = _CrtDumpMemoryLeaks();
    SLANG_UNUSED(memleakDetected);
    SLANG_ASSERT(!memleakDetected);
#endif

    return result;
}
#endif
