// slang-remastered-dump-main.cpp

//
// # The Dump Tool of the Remastered Front End
//
// This file implements `slang-remastered-dump`, a command-line tool with which a
// contributor looks at what the remastered front end makes of a source file, and with
// which a test checks the front end against many source files at once. The tool links
// the front end as a static library, so it runs without a compiler library.
//
// The tool has eight modes, which the first argument selects:
//
// - `-tokens <file>` lexes a source file and writes the token dump of
//   `slang-remastered-token-dump.h` to standard output, and then the diagnostics of the
//   lexer to standard error. With `-trivia` before the file, the dump shows trivia as
//   well.
// - `-cst <file>` lexes and parses a source file, as a module of one source unit, and
//   writes the dump of its syntax tree, as `slang-remastered-cst-dump.h` describes it,
//   to standard output, and then the diagnostics of the lexer and of the parser to
//   standard error. With `-every-token` before the file, the dump shows every token
//   that a node holds.
// - `-decls <file>` lexes and parses a source file, as a module of one source unit,
//   collects and validates its declarations, and writes the dump of the binding of the
//   module, as `slang-remastered-decl-dump.h` describes it, to standard output, and
//   then the diagnostics of every step to standard error.
// - `-hir <file>` checks a source file with `checkModule`, as a module of one source
//   unit that imports the core module, and writes the dump of the binding of the module
//   to standard output, with the fact of each analysis beside the declaration that the
//   fact is about, and then the diagnostics of every step to standard error.
// - `-check-lexer <path>...` lexes each file that a path names, and each `.slang` file
//   that a directory that a path names holds at any depth. It checks that the lexer
//   reproduces the text of each file: that the token list ends with the
//   end-of-source-unit token, and that the spellings of the lexemes of the token list,
//   one after another, are the text. It ignores the diagnostics of the lexer, because
//   most `.slang` files of the repository are written in the legacy language.
// - `-check-parser <path>...` lexes and parses each file that `-check-lexer` would
//   check for the same paths, each as a module of one source unit, and checks that the
//   syntax tree of each file has the properties that `verifySyntaxTree` checks. It
//   ignores the diagnostics of the lexer and of the parser, for the same reason. A run
//   therefore shows, for the files that it checked, that the parser finishes on tokens
//   that do not fit the grammar, and that it builds a tree with those properties from
//   them.
// - `-check-decls <path>...` lexes and parses each file as `-check-parser` does, and
//   then collects and validates the declarations of each. It checks that the
//   declarations of each file have the properties that `verifyDeclarations` checks, and
//   ignores every diagnostic. A run therefore shows that the collection and the
//   validation finish on a syntax tree that came from tokens that do not fit the
//   grammar.
// - `-check-hir <path>...` checks each file with `checkModule`, as `-hir` does. It
//   checks that the declarations of each file have the properties that
//   `verifyDeclarations` checks, and that the facts about them have the properties that
//   `verifyAnalyses` checks, and ignores every diagnostic. A run therefore shows that
//   the checker finishes on declarations that came from tokens that do not fit the
//   grammar, and leaves a fact for each analysis and each declaration that the analysis
//   is about.
//
// The front end does not open files, so the tool reads each file and gives its bytes to
// a source manager. The text of a file is the text of the source file that the source
// manager makes of those bytes: the source manager removes a byte-order mark, and
// decodes a file that it judges to be in an encoding other than UTF-8.
//
// The tool exits with one of three codes:
//
// - 0 when the mode did its work, and a mode that checks files found at least one file
//   and no failure
// - 1 when a file or a path could not be read, or a mode that checks files found a
//   failure or no file at all
// - 2 when the arguments are not those of a mode
//

#include "core/slang-io.h"
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-validation.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-dump.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"
#include "slang-remastered/front-end/hir/slang-remastered-decl-dump.h"
#include "slang-remastered/front-end/hir/slang-remastered-decl-verifier.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "slang-remastered/front-end/lexer/slang-remastered-token-dump.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"

#include <stdio.h>

// The tool uses the names that the front end imports from the rest of the compiler, such
// as `String` and `SourceManager`, through the namespace of the front end, in which
// `Token` and `Lexeme` are the types of the front end and not those of
// `source/compiler-core/`.
//
using namespace SlangRemastered;
using Slang::File;
using Slang::Path;
using Slang::PathInfo;

namespace
{

/// The size, in bytes, of each block of the memory arena that holds the nodes of a
/// syntax tree, and the declarations that the checker collects from it.
///
const size_t kSyntaxTreeArenaBlockSize = 64 * 1024;

/// A source file that the tool has read and lexed, with everything that owns a part of
/// the result.
///
struct LexedFile
{
    SourceManager sourceManager;
    DiagnosticSink sink;
    TokenPool pool;
    TokenList tokenList;

    /// The source view of the file, once `read` has succeeded.
    ///
    SourceView* sourceView = nullptr;

    /// The text of the file, as the source file of the source manager holds it.
    ///
    UnownedStringSlice text;

    /// Read the file at `path`. Returns a failure when the file cannot be read.
    ///
    SlangResult read(const String& path)
    {
        // We give the source manager the bytes of the file as they are. The source
        // manager decodes a file that it judges to be in an encoding other than UTF-8,
        // and `File::readAllText` would decode the file a first time before that.
        //
        List<unsigned char> bytes;
        SLANG_RETURN_ON_FAIL(File::readAllBytes(path, bytes));
        const String contents(
            UnownedStringSlice((const char*)bytes.getBuffer(), size_t(bytes.getCount())));

        sourceManager.initialize(nullptr, nullptr);
        sink.init(&sourceManager, nullptr);
        SourceFile* sourceFile =
            sourceManager.createSourceFileWithString(PathInfo::makePath(path), contents);
        sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
        text = sourceView->getContent();
        return SLANG_OK;
    }

    /// Read the file at `path` and lex it. Returns a failure when the file cannot be
    /// read.
    ///
    SlangResult readAndLex(const String& path)
    {
        SLANG_RETURN_ON_FAIL(read(path));
        tokenList = lexSourceUnit(makePlainSourceUnit(sourceView), pool, &sink);
        return SLANG_OK;
    }
};

/// Collects the entries of one directory: the paths of the `.slang` files that the
/// directory holds directly, and the paths of its subdirectories.
///
struct DirectoryVisitor : Path::Visitor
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

    void accept(Path::Type type, const UnownedStringSlice& name) override
    {
        const String path = Path::combine(directoryPath, String(name));
        if (type == Path::Type::Directory)
            subdirectoryPaths.add(path);
        else if (type == Path::Type::File && name.endsWith(".slang"))
            filePaths.add(path);
    }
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
    if (SLANG_FAILED(Path::getPathType(path, &pathType)))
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
    Path::find(path, nullptr, &visitor);
    outFilePaths.addRange(visitor.filePaths);
    bool wasEverySubdirectoryExamined = true;
    for (const String& subdirectoryPath : visitor.subdirectoryPaths)
    {
        if (!collectFilePaths(subdirectoryPath, outFilePaths))
            wasEverySubdirectoryExamined = false;
    }
    return wasEverySubdirectoryExamined;
}

/// Do the spellings of the lexemes of the token list of `file`, one after another, make
/// up the text of `file`?
///
static bool doesTokenListReproduceText(const LexedFile& file)
{
    // The lexemes of a token stand in the order of its leading trivia, its raw lexeme,
    // and its trailing trivia, and the tokens stand in the order of the list. We walk the
    // lexemes in that order with an offset into the text, and compare the spelling of
    // each lexeme with the bytes of the text at the offset. The check does not look at
    // the source locations of the lexemes.
    //
    const UnownedStringSlice text = file.text;
    Index offset = 0;
    auto doesSpellingFollow = [&](UnownedStringSlice spelling)
    {
        if (offset + spelling.getLength() > text.getLength())
            return false;
        if (text.subString(offset, spelling.getLength()) != spelling)
            return false;
        offset += spelling.getLength();
        return true;
    };

    for (const Token& token : file.tokenList.tokens)
    {
        for (const Lexeme trivia : token.getLeadingTrivia())
        {
            if (!doesSpellingFollow(trivia.getSpelling()))
                return false;
        }
        if (!doesSpellingFollow(token.getSpelling()))
            return false;
        for (const Lexeme trivia : token.getTrailingTrivia())
        {
            if (!doesSpellingFollow(trivia.getSpelling()))
                return false;
        }
    }
    return offset == text.getLength();
}

/// Check the token list of the file at `filePath`, for the mode `-check-lexer`. Writes a
/// message to standard error and returns `false` when a check fails.
///
static bool checkLexerOnFile(const String& filePath)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(filePath)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        return false;
    }

    // `lexSourceUnit` promises a list that ends with the end-of-source-unit token.
    //
    const List<Token>& tokens = file.tokenList.tokens;
    if (tokens.getCount() == 0 || tokens.getLast().getKind() != LexemeKind::EndOfSourceUnit)
    {
        fprintf(
            stderr,
            "%s: the token list does not end with the end-of-source-unit token\n",
            filePath.getBuffer());
        return false;
    }

    if (!doesTokenListReproduceText(file))
    {
        fprintf(
            stderr,
            "%s: the token list does not reproduce the text of the file\n",
            filePath.getBuffer());
        return false;
    }
    return true;
}

/// Check the syntax tree of the file at `filePath`, for the mode `-check-parser`. Writes
/// a message to standard error and returns `false` when the tool cannot read the file,
/// or when the tree lacks a property that `verifySyntaxTree` checks.
///
static bool checkParserOnFile(const String& filePath)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(filePath)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        return false;
    }

    MemoryArena arena(kSyntaxTreeArenaBlockSize);
    const ParsedSourceUnit parsedSourceUnit = parseSourceUnit(file.tokenList, arena, &file.sink);
    StringBuilder problem;
    if (!verifySyntaxTree(parsedSourceUnit.tree, problem))
    {
        fprintf(stderr, "%s: %s\n", filePath.getBuffer(), problem.getBuffer());
        return false;
    }
    return true;
}

/// Check the declarations of the file at `filePath`, for the mode `-check-decls`. Writes
/// a message to standard error and returns `false` when the tool cannot read the file,
/// or when the declarations lack a property that `verifyDeclarations` checks.
///
static bool checkDeclarationsOfFile(const String& filePath)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(filePath)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        return false;
    }

    // The validation reports to the sink of the file, which nothing reads: the mode
    // only needs the validation to finish.
    //
    MemoryArena arena(kSyntaxTreeArenaBlockSize);
    const ParsedSourceUnit parsedSourceUnit = parseSourceUnit(file.tokenList, arena, &file.sink);
    const SyntaxTree* tree = &parsedSourceUnit.tree;
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        arena);
    validateDeclarations(makeConstArrayView(&tree, 1), moduleBinding, &file.sink);

    StringBuilder problem;
    if (!verifyDeclarations(moduleBinding, problem))
    {
        fprintf(stderr, "%s: %s\n", filePath.getBuffer(), problem.getBuffer());
        return false;
    }
    return true;
}

/// Check the module of the file at `filePath`, for the mode `-check-hir`. Writes a
/// message to standard error and returns `false` when the tool cannot read the file, or
/// when the declarations or the facts of the module lack a property that
/// `verifyDeclarations` or `verifyAnalyses` checks.
///
static bool checkModuleOfFile(const String& filePath)
{
    LexedFile file;
    if (SLANG_FAILED(file.read(filePath)))
    {
        fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
        return false;
    }

    // Every step reports to the sink of the file, which nothing reads: the mode only
    // needs the steps to finish, and to leave declarations and facts that verify.
    //
    CompileScope compileScope;
    const SourceUnit sourceUnit = makePlainSourceUnit(file.sourceView);
    const CheckedModule module =
        checkModule(compileScope, makeConstArrayView(&sourceUnit, 1), &file.sink);

    StringBuilder problem;
    if (!verifyDeclarations(module.binding, problem) ||
        !verifyAnalyses(module.binding, compileScope.analyses, problem))
    {
        fprintf(stderr, "%s: %s\n", filePath.getBuffer(), problem.getBuffer());
        return false;
    }
    return true;
}

/// Run a mode that checks files on the paths `paths`, with `checkFile` as the check of
/// one file. Returns the exit code of the tool.
///
/// `checkFile` checks the file at `filePath`. When the file fails the check, or the
/// function cannot read it, the function writes a message to standard error and
/// returns `false`. This function only counts the files and the failures.
///
static int checkFiles(const List<String>& paths, bool (*checkFile)(const String& filePath))
{
    // A path that cannot be examined is a failure, so that a run with a mistaken path
    // does not pass for a run that checked what it was asked to check.
    //
    Index failureCount = 0;
    List<String> filePaths;
    for (const String& path : paths)
    {
        if (collectFilePaths(path, filePaths))
            continue;
        fprintf(stderr, "%s: cannot examine the path\n", path.getBuffer());
        ++failureCount;
    }

    for (const String& filePath : filePaths)
    {
        if (!checkFile(filePath))
            ++failureCount;
    }

    printf("%d files checked, %d failures\n", int(filePaths.getCount()), int(failureCount));
    if (failureCount > 0)
        return 1;

    // A run that found no file checked nothing, which is more likely a mistaken path than
    // an intended run.
    //
    if (filePaths.getCount() == 0)
        return 1;
    return 0;
}

/// Run the mode `-tokens` on the file at `path`. Returns the exit code of the tool.
///
static int dumpTokensOfFile(const String& path, const TokenDumpOptions& options)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(path)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    // The dump goes to standard output, and the diagnostics follow it on standard error,
    // so that a caller can take either without the other.
    //
    StringBuilder dump;
    dumpTokens(file.tokenList, &file.sourceManager, options, dump);
    fwrite(dump.getBuffer(), 1, size_t(dump.getLength()), stdout);
    fwrite(
        file.sink.outputBuffer.getBuffer(),
        1,
        size_t(file.sink.outputBuffer.getLength()),
        stderr);
    return 0;
}

/// Run the mode `-cst` on the file at `path`. Returns the exit code of the tool.
///
static int dumpSyntaxTreeOfFile(const String& path, const CSTDumpOptions& options)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(path)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    MemoryArena arena(kSyntaxTreeArenaBlockSize);
    const ParsedSourceUnit parsedSourceUnit = parseSourceUnit(file.tokenList, arena, &file.sink);
    StringBuilder dump;
    dumpCSTNode(parsedSourceUnit.tree.root, file.tokenList, options, dump);
    dump << "\n";

    // The dump goes to standard output, and the diagnostics follow it on standard error,
    // as in the mode `-tokens`.
    //
    fwrite(dump.getBuffer(), 1, size_t(dump.getLength()), stdout);
    fwrite(
        file.sink.outputBuffer.getBuffer(),
        1,
        size_t(file.sink.outputBuffer.getLength()),
        stderr);
    return 0;
}

/// Write `dump` to standard output, and then the diagnostics that the sink of `file`
/// holds to standard error, as the mode `-tokens` does. Returns the exit code of the
/// tool.
///
static int writeDumpAndDiagnostics(const StringBuilder& dump, const LexedFile& file)
{
    fwrite(dump.getBuffer(), 1, size_t(dump.getLength()), stdout);
    fwrite(
        file.sink.outputBuffer.getBuffer(),
        1,
        size_t(file.sink.outputBuffer.getLength()),
        stderr);
    return 0;
}

/// Run the mode `-decls` on the file at `path`. Returns the exit code of the tool.
///
static int dumpDeclarationsOfFile(const String& path)
{
    LexedFile file;
    if (SLANG_FAILED(file.readAndLex(path)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    MemoryArena arena(kSyntaxTreeArenaBlockSize);
    const ParsedSourceUnit parsedSourceUnit = parseSourceUnit(file.tokenList, arena, &file.sink);
    const SyntaxTree* tree = &parsedSourceUnit.tree;
    const DeclBinding* moduleBinding = collectDeclarations(
        makeConstArrayView(&tree, 1),
        ConstArrayView<const DeclBinding*>(),
        arena);
    validateDeclarations(makeConstArrayView(&tree, 1), moduleBinding, &file.sink);

    DeclDumpOptions options;
    options.shouldBreakLines = true;
    StringBuilder dump;
    dumpDeclBinding(moduleBinding, options, dump);
    dump << "\n";
    return writeDumpAndDiagnostics(dump, file);
}

/// Run the mode `-hir` on the file at `path`. Returns the exit code of the tool.
///
static int dumpCheckedModuleOfFile(const String& path)
{
    LexedFile file;
    if (SLANG_FAILED(file.read(path)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

    CompileScope compileScope;
    const SourceUnit sourceUnit = makePlainSourceUnit(file.sourceView);
    const CheckedModule module =
        checkModule(compileScope, makeConstArrayView(&sourceUnit, 1), &file.sink);

    DeclDumpOptions options;
    options.shouldBreakLines = true;
    options.analyses = &compileScope.analyses;
    StringBuilder dump;
    dumpDeclBinding(module.binding, options, dump);
    dump << "\n";
    return writeDumpAndDiagnostics(dump, file);
}

int main(int argc, char** argv)
{
    static const char kUsage[] = "usage: slang-remastered-dump -tokens [-trivia] <file>\n"
                                 "       slang-remastered-dump -cst [-every-token] <file>\n"
                                 "       slang-remastered-dump -decls <file>\n"
                                 "       slang-remastered-dump -hir <file>\n"
                                 "       slang-remastered-dump -check-lexer <path>...\n"
                                 "       slang-remastered-dump -check-parser <path>...\n"
                                 "       slang-remastered-dump -check-decls <path>...\n"
                                 "       slang-remastered-dump -check-hir <path>...\n";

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

    // The first argument names the mode, and the rest are the arguments of the mode.
    //
    const String mode = arguments[0];
    arguments.removeAt(0);
    if (mode == "-check-lexer")
        return checkFiles(arguments, checkLexerOnFile);
    if (mode == "-check-parser")
        return checkFiles(arguments, checkParserOnFile);
    if (mode == "-check-decls")
        return checkFiles(arguments, checkDeclarationsOfFile);
    if (mode == "-check-hir")
        return checkFiles(arguments, checkModuleOfFile);

    // The mode `-tokens` takes one file, after an optional `-trivia`.
    //
    if (mode == "-tokens")
    {
        TokenDumpOptions options;
        if (arguments[0] == "-trivia")
        {
            options.shouldShowTrivia = true;
            arguments.removeAt(0);
        }
        if (arguments.getCount() == 1)
            return dumpTokensOfFile(arguments[0], options);
    }

    // The mode `-cst` takes one file, after an optional `-every-token`.
    //
    if (mode == "-cst")
    {
        CSTDumpOptions options;
        options.shouldBreakLines = true;
        if (arguments[0] == "-every-token")
        {
            options.shouldShowEveryToken = true;
            arguments.removeAt(0);
        }
        if (arguments.getCount() == 1)
            return dumpSyntaxTreeOfFile(arguments[0], options);
    }

    // The modes `-decls` and `-hir` each take one file.
    //
    if (mode == "-decls" && arguments.getCount() == 1)
        return dumpDeclarationsOfFile(arguments[0]);
    if (mode == "-hir" && arguments.getCount() == 1)
        return dumpCheckedModuleOfFile(arguments[0]);

    // When execution reaches this point, the arguments are those of no mode.
    //
    fputs(kUsage, stderr);
    return 2;
}
