// slang-remastered-ir-dump-main.cpp

//
// # The IR Dump Tool of the Remastered Front End
//
// This file implements `slang-remastered-ir-dump`, a command-line tool with which a
// contributor looks at the IR that lowering makes of a source file, and with which the
// tests check lowering. `../lowering/lowering.md` describes lowering.
//
// The tool links the common objects of the compiler, because they define the IR. That
// sets it apart from `slang-remastered-dump`, which shows what the front end makes of a
// source file up to the HIR, and links no part of the compiler.
//
// The tool has three modes, which the first argument selects:
//
// - `-ir <file>` checks a source file with `checkModule`, as a module of one source
//   unit that imports the core module. When the check reports no error, the tool lowers
//   the module and writes the IR, as `printSlangIRAssembly` writes it, to standard
//   output. It then writes the diagnostics of every step to standard error.
// - `-test-ir <path>...` looks at each `.slang` file that has an *expected file* beside
//   it, whose name is the name of the source file followed by `.expected-ir`. It checks
//   that what `-ir` writes to standard output for the source file is the text of the
//   expected file. A source file without an expected file is not a test, and the mode
//   skips it.
// - `-check-ir <path>...` checks each file as `-ir` does, lowers each module whose
//   check reports no error, and validates the IR of each module that lowering reports
//   no error for, with `validateIRModule`. Most `.slang` files of the repository are
//   written in the legacy language and do not check without an error, so a run shows
//   that lowering finishes on the modules that do, and leaves valid IR for those that
//   it reports nothing about. The
//   mode writes how many modules it lowered, so that a reader can tell how much a run
//   has shown.
//
// A path of the last two modes names a file, or a directory, which stands for each
// `.slang` file that it holds at any depth.
//
// A mode that takes paths *examines* a file when it does its work on the file: `-test-ir`
// examines each file that is a test, and `-check-ir` examines each file whose module it
// lowers.
//
// The tool exits with one of three codes:
//
// - 0 when the mode did its work, and a mode that takes paths examined at least one
//   file and found no failure
// - 1 when a file or a path could not be read, or a mode that takes paths found a
//   failure or examined no file at all
// - 2 when the arguments are not those of a mode
//

#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/lowering/slang-remastered-lowering.h"
#include "slang-remastered/tool-support/slang-remastered-tool-support.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-validate.h"
#include "slang/slang-compiler-api.h"
#include "slang/slang-global-session.h"

#include <stdio.h>

// The tool names the types of the front end, and the names that the front end imports
// from the rest of the compiler, without a qualifier. It writes `Slang::` before every
// other name of the compiler, so that a reader can tell the two apart.
//
using namespace SlangRemastered;

namespace
{

/// A source file that the tool has loaded, checked and, when it could, lowered, with
/// everything that owns a part of the result.
///
struct LoweredFile : LoadedSourceFile
{
    CompileScope compileScope;

    /// The IR of the module of the file, or null when the check of the module reported
    /// an error.
    ///
    Slang::RefPtr<Slang::IRModule> irModule;

    /// Did lowering report an error? The IR is then incomplete.
    ///
    bool hasLoweringError = false;

    /// Load the file at `path`, check it as a module of one source unit, and lower the
    /// module when the check reports no error. `session` is the global session that
    /// the IR module belongs to.
    ///
    /// Returns a failure when the file cannot be read.
    ///
    SlangResult loadAndLower(const String& path, Slang::Session* session)
    {
        SLANG_RETURN_ON_FAIL(load(path));

        const SourceUnit sourceUnit = makePlainSourceUnit(sourceView);
        const CheckedModule module =
            checkModule(compileScope, makeConstArrayView(&sourceUnit, 1), &sink);
        if (sink.getErrorCount() != 0)
            return SLANG_OK;

        // The tool shows the IR of a module by itself, which is part of no program, so
        // it has lowering give no function the decorations of an entry point, and
        // export no program parameter and no field.
        //
        irModule = Slang::IRModule::create(session);

        // Lowering makes the link names of a module from the name of its IR module, and
        // we give the IR module the name that the module states.
        //
        irModule->setName(session->getNamePool()->getName(String(module.binding->name)));
        lowerModule(
            compileScope,
            module,
            ConstArrayView<EntryPointDecorations>(),
            ConstArrayView<ExportOfDeclaration>(),
            irModule,
            &sink);
        hasLoweringError = sink.getErrorCount() != 0;
        return SLANG_OK;
    }

    /// Append the IR of the module to `builder`, as the mode `-ir` writes it. The file
    /// must have IR.
    ///
    void appendIR(StringBuilder& builder)
    {
        SLANG_ASSERT(irModule);
        Slang::IRDumpOptions options;
        Slang::printSlangIRAssembly(builder, irModule, options, &sourceManager);
    }
};

/// What a mode that takes paths has counted so far.
///
struct FileCounts
{
    /// The number of source files that the paths of the run stand for.
    ///
    Index fileCount = 0;

    /// The number of files that the mode examined: the modules that `-check-ir`
    /// lowered, and the tests that `-test-ir` ran.
    ///
    Index examinedCount = 0;

    /// The number of files that failed, and of paths whose source files could not be
    /// found.
    ///
    Index failureCount = 0;
};

} // namespace

/// Get `text` without its carriage returns, so that each line ends with a single line
/// feed.
///
/// A checkout can give a text file either kind of line ending, so a comparison of two
/// texts has to ignore the difference.
///
static String getTextWithLineFeeds(const UnownedStringSlice& text)
{
    StringBuilder builder;
    for (Index i = 0; i < text.getLength(); i++)
    {
        if (text[i] != '\r')
            builder.appendChar(text[i]);
    }
    return builder.produceString();
}

/// Run the mode `-ir` on the file at `path`. Returns the exit code of the tool.
///
static int dumpIROfFile(const String& path, Slang::Session* session)
{
    LoweredFile file;
    if (SLANG_FAILED(file.loadAndLower(path, session)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    // A file whose check reports an error has no IR, and the mode then writes only the
    // diagnostics.
    //
    StringBuilder dump;
    if (file.irModule)
        file.appendIR(dump);
    writeDumpAndDiagnostics(dump, file.sink);
    return 0;
}

/// When the source file at `filePath` has an expected file beside it, compare its IR
/// with that file, for the mode `-test-ir`, and count the outcome in `counts`.
///
static void testIROfFile(const String& filePath, Slang::Session* session, FileCounts& counts)
{
    // A source file without an expected file is no test.
    //
    const String expectedPath = filePath + ".expected-ir";
    if (!Slang::File::exists(expectedPath))
        return;
    counts.examinedCount++;

    String expectedText;
    if (SLANG_FAILED(Slang::File::readAllText(expectedPath, expectedText)))
    {
        fprintf(stderr, "%s: cannot read the file\n", expectedPath.getBuffer());
        counts.failureCount++;
        return;
    }

    LoweredFile file;
    if (SLANG_FAILED(file.loadAndLower(filePath, session)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        counts.failureCount++;
        return;
    }

    // A file whose check reports an error has no IR, and the mode `-ir` then writes
    // nothing to standard output.
    //
    StringBuilder actualText;
    if (file.irModule)
        file.appendIR(actualText);
    if (getTextWithLineFeeds(actualText.getUnownedSlice()) ==
        getTextWithLineFeeds(expectedText.getUnownedSlice()))
        return;

    // We show the whole of both texts and the diagnostics, because a person who reads a
    // failure wants to see what the IR is now, and not only that it changed.
    //
    counts.failureCount++;
    fprintf(
        stderr,
        "%s: the IR is not the IR of the expected file\n--- expected ---\n%s\n--- actual ---\n%s\n",
        filePath.getBuffer(),
        expectedText.getBuffer(),
        actualText.getBuffer());
    writeDiagnostics(file.sink);
}

/// Lower the module of the file at `filePath` and validate its IR, for the mode
/// `-check-ir`, and count the outcome in `counts`.
///
static void checkIROfFile(const String& filePath, Slang::Session* session, FileCounts& counts)
{
    LoweredFile file;
    if (SLANG_FAILED(file.loadAndLower(filePath, session)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        counts.failureCount++;
        return;
    }

    // A module that does not check has no IR, and the IR of a module with a construct
    // that lowering does not support is incomplete, so the mode validates neither.
    //
    if (!file.irModule)
        return;
    counts.examinedCount++;
    if (file.hasLoweringError)
        return;

    // The validation reports a failure as an internal error, and the sink ends an
    // internal error by throwing the exception with which the compiler abandons a
    // compilation, after it has added the message to its buffer.
    //
    try
    {
        Slang::validateIRModule(file.irModule, &file.sink);
    }
    catch (const Slang::AbortCompilationException&)
    {
        fprintf(stderr, "%s: the IR of the module is not valid\n", filePath.getBuffer());
        writeDiagnostics(file.sink);
        counts.failureCount++;
    }
}

/// Run a mode that takes paths on the paths `paths`, with `examineFile` as the work of
/// the mode on one file, and `examinedNoun` as the plural noun for what the mode
/// counts in `FileCounts::examinedCount`. Returns the exit code of the tool.
///
static int examineFiles(
    const List<String>& paths,
    Slang::Session* session,
    void (*examineFile)(const String& filePath, Slang::Session* session, FileCounts& counts),
    const char* examinedNoun)
{
    // A path whose source files cannot be found is a failure, so that a run with a
    // mistaken path does not pass for a run that examined what it was asked to examine.
    //
    FileCounts counts;
    List<String> filePaths;
    counts.failureCount = collectSourceFilePathsOfEach(paths, filePaths);

    for (const String& filePath : filePaths)
    {
        counts.fileCount++;
        examineFile(filePath, session, counts);
    }

    printf(
        "%d files, %d %s, %d failures\n",
        int(counts.fileCount),
        int(counts.examinedCount),
        examinedNoun,
        int(counts.failureCount));

    // A run that examined nothing has shown nothing, so it does not pass either.
    //
    if (counts.failureCount != 0 || counts.examinedCount == 0)
        return 1;
    return 0;
}

int main(int argc, char** argv)
{
    static const char kUsage[] = "usage: slang-remastered-ir-dump -ir <file>\n"
                                 "       slang-remastered-ir-dump -test-ir <path>...\n"
                                 "       slang-remastered-ir-dump -check-ir <path>...\n";

    // Each mode takes its name and at least one more argument.
    //
    List<String> arguments;
    for (int argumentIndex = 1; argumentIndex < argc; ++argumentIndex)
        arguments.add(String(argv[argumentIndex]));
    if (arguments.getCount() < 2)
    {
        fputs(kUsage, stderr);
        return 2;
    }

    // An IR module belongs to a global session of the compiler, so the tool creates
    // one, which every module that it lowers shares.
    //
    Slang::ComPtr<slang::IGlobalSession> globalSession;
    if (SLANG_FAILED(slang_createGlobalSession(SLANG_API_VERSION, globalSession.writeRef())))
    {
        fputs("cannot create a global session\n", stderr);
        return 1;
    }
    const Slang::ComPtr<Slang::Session> session = Slang::asInternal(globalSession);

    // The first argument names the mode, and the rest are the arguments of the mode.
    //
    const String mode = arguments[0];
    arguments.removeAt(0);
    if (mode == "-ir" && arguments.getCount() == 1)
        return dumpIROfFile(arguments[0], session);
    if (mode == "-test-ir")
        return examineFiles(arguments, session, testIROfFile, "tests");
    if (mode == "-check-ir")
        return examineFiles(arguments, session, checkIROfFile, "modules lowered");

    // When execution reaches this point, the arguments are those of no mode.
    //
    fputs(kUsage, stderr);
    return 2;
}
