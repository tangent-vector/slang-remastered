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
//   that lowering finishes on the modules that do, and leaves valid IR for them. The
//   mode writes how many modules it lowered, so that a reader can tell how much a run
//   has shown.
//
// A path of the last two modes names a file, or a directory, which stands for each
// `.slang` file that it holds at any depth.
//
// The tool exits with one of three codes:
//
// - 0 when the mode did its work, and a mode that takes paths found at least one file
//   and no failure
// - 1 when a file or a path could not be read, or a mode that takes paths found a
//   failure or no file at all
// - 2 when the arguments are not those of a mode
//

#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/lowering/slang-remastered-lowering.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-validate.h"
#include "slang/slang-compiler-api.h"
#include "slang/slang-global-session.h"

#include <stdio.h>

// The tool names the types of the front end without a qualifier, and writes `Slang::`
// before each name of the compiler, so that a reader can tell the two apart.
//
using namespace SlangRemastered;

namespace
{

/// A source file that the tool has checked and, when it could, lowered, with everything
/// that owns a part of the result.
///
struct LoweredFile
{
    SourceManager sourceManager;
    DiagnosticSink sink;
    CompileScope compileScope;

    /// The IR of the module of the file, or null when the check of the module reported
    /// an error.
    ///
    Slang::RefPtr<Slang::IRModule> irModule;

    /// Did lowering report an error? The IR is then incomplete.
    ///
    bool hasLoweringError = false;

    /// Read the file at `path`, check it as a module of one source unit, and lower the
    /// module when the check reports no error. `session` is the global session that
    /// the IR module belongs to.
    ///
    /// Returns a failure when the file cannot be read.
    ///
    SlangResult readAndLower(const String& path, Slang::Session* session)
    {
        // We give the source manager the bytes of the file as they are, and it decodes
        // a file that it judges to be in an encoding other than UTF-8.
        //
        List<unsigned char> bytes;
        SLANG_RETURN_ON_FAIL(Slang::File::readAllBytes(path, bytes));
        const String contents(
            UnownedStringSlice((const char*)bytes.getBuffer(), size_t(bytes.getCount())));

        sourceManager.initialize(nullptr, nullptr);
        sink.init(&sourceManager, nullptr);
        SourceFile* sourceFile =
            sourceManager.createSourceFileWithString(Slang::PathInfo::makePath(path), contents);
        SourceView* sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());

        const SourceUnit sourceUnit = makePlainSourceUnit(sourceView);
        const CheckedModule module =
            checkModule(compileScope, makeConstArrayView(&sourceUnit, 1), &sink);
        if (sink.getErrorCount() != 0)
            return SLANG_OK;

        irModule = Slang::IRModule::create(session);
        lowerModule(compileScope, module, irModule, &sink);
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

/// Collects the entries of one directory: the paths of the `.slang` files that the
/// directory holds directly, and the paths of its subdirectories.
///
struct DirectoryVisitor : Slang::Path::Visitor
{
    /// The path of the directory, which the client sets before the visit.
    ///
    String directoryPath;

    /// The paths of the `.slang` files of the directory.
    ///
    List<String> filePaths;

    /// The paths of the subdirectories of the directory.
    ///
    List<String> subdirectoryPaths;

    void accept(Slang::Path::Type type, const UnownedStringSlice& name) override
    {
        const String path = Slang::Path::combine(directoryPath, String(name));
        if (type == Slang::Path::Type::Directory)
            subdirectoryPaths.add(path);
        else if (type == Slang::Path::Type::File && name.endsWith(".slang"))
            filePaths.add(path);
    }
};

/// What a mode that takes paths has counted so far.
///
struct FileCounts
{
    /// The number of files that the mode looked at.
    ///
    Index fileCount = 0;

    /// The number of files that the mode did its work on: the modules that `-check-ir`
    /// lowered, and the tests that `-test-ir` ran.
    ///
    Index examinedCount = 0;

    /// The number of files that failed, and of paths that could not be examined.
    ///
    Index failureCount = 0;
};

} // namespace

/// Append to `outFilePaths` the paths of the files that `path` stands for.
///
/// A path that names a file stands for that file, whatever its extension. A path that
/// names a directory stands for each `.slang` file that the directory holds at any
/// depth. Returns `false` when `path` names nothing that the tool can examine.
///
static bool collectFilePaths(const String& path, List<String>& outFilePaths)
{
    SlangPathType pathType;
    if (SLANG_FAILED(Slang::Path::getPathType(path, &pathType)))
        return false;
    if (pathType == SLANG_PATH_TYPE_FILE)
    {
        outFilePaths.add(path);
        return true;
    }

    // The visitor collects the entries of one directory, so we visit each subdirectory
    // in turn. A subdirectory that cannot be examined makes the whole path fail.
    //
    DirectoryVisitor visitor;
    visitor.directoryPath = path;
    Slang::Path::find(path, nullptr, &visitor);
    outFilePaths.addRange(visitor.filePaths);
    bool wasEverySubdirectoryExamined = true;
    for (const String& subdirectoryPath : visitor.subdirectoryPaths)
    {
        if (!collectFilePaths(subdirectoryPath, outFilePaths))
            wasEverySubdirectoryExamined = false;
    }
    return wasEverySubdirectoryExamined;
}

/// Get `text` with each line ending as a single line feed.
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

/// Write the diagnostics that the sink of `file` holds to standard error.
///
static void writeDiagnostics(const LoweredFile& file)
{
    fwrite(
        file.sink.outputBuffer.getBuffer(),
        1,
        size_t(file.sink.outputBuffer.getLength()),
        stderr);
}

/// Run the mode `-ir` on the file at `path`. Returns the exit code of the tool.
///
static int dumpIROfFile(const String& path, Slang::Session* session)
{
    LoweredFile file;
    if (SLANG_FAILED(file.readAndLower(path, session)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    if (file.irModule)
    {
        StringBuilder dump;
        file.appendIR(dump);
        fwrite(dump.getBuffer(), 1, size_t(dump.getLength()), stdout);
    }
    writeDiagnostics(file);
    return 0;
}

/// Run the test that the source file at `filePath` is, for the mode `-test-ir`, when
/// the file has an expected file beside it, and count the outcome in `counts`.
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
    if (SLANG_FAILED(file.readAndLower(filePath, session)))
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
    writeDiagnostics(file);
}

/// Lower the module of the file at `filePath` and validate its IR, for the mode
/// `-check-ir`, and count the outcome in `counts`.
///
static void checkIROfFile(const String& filePath, Slang::Session* session, FileCounts& counts)
{
    LoweredFile file;
    if (SLANG_FAILED(file.readAndLower(filePath, session)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        counts.failureCount++;
        return;
    }

    // A module that does not check has no IR, and the IR of a module with a construct
    // that lowering does not support is incomplete, so neither has IR to validate.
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
        writeDiagnostics(file);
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
    // A path that cannot be examined is a failure, so that a run with a mistaken path
    // does not pass for a run that examined what it was asked to examine.
    //
    FileCounts counts;
    List<String> filePaths;
    for (const String& path : paths)
    {
        if (collectFilePaths(path, filePaths))
            continue;
        fprintf(stderr, "%s: cannot examine the path\n", path.getBuffer());
        counts.failureCount++;
    }

    for (const String& filePath : filePaths)
    {
        counts.fileCount++;
        examineFile(filePath, session, counts);
    }

    // A run that examined nothing has shown nothing, so it does not pass either.
    //
    printf(
        "%d files, %d %s, %d failures\n",
        int(counts.fileCount),
        int(counts.examinedCount),
        examinedNoun,
        int(counts.failureCount));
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
