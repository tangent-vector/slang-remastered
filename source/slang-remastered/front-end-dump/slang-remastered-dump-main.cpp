// slang-remastered-dump-main.cpp

//
// # The Dump Tool of the Remastered Front End
//
// This file implements `slang-remastered-dump`, a command-line tool with which a
// contributor looks at what the remastered front end makes of a source file, and with
// which a test checks the front end against many source files at once. The tool links
// the front end as a static library, so it runs without a compiler library.
//
// The tool has two modes, which the first argument selects:
//
// - `-tokens <file>` lexes a source file and writes the token dump of
//   `slang-remastered-token-dump.h` to standard output, and the diagnostics of the lexer
//   to standard error. With `-trivia` before the file, the dump shows trivia as well.
// - `-check-lexer <path>...` lexes each `.slang` file that a path names or, for a
//   directory, holds at any depth, and checks that the lexer reproduces the file: that
//   the spellings of the lexemes of the token list, one after another, are the text of
//   the file. It ignores the diagnostics of the lexer, because most of those files are
//   written in the legacy language.
//
// The front end does not open files, so the tool reads each file and gives the front end
// its text.
//

#include "core/slang-io.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "slang-remastered/front-end/lexer/slang-remastered-token-dump.h"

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

/// A source file that the tool has read and lexed, with everything that owns a part of
/// the result.
///
struct LexedFile
{
    SourceManager sourceManager;
    DiagnosticSink sink;
    TokenPool pool;
    TokenList tokenList;

    /// The text of the file, as the source file of the source manager holds it.
    ///
    UnownedStringSlice text;

    /// Read the file at `path` and lex it. Returns a failure when the file cannot be
    /// read.
    ///
    SlangResult load(const String& path)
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
        SourceView* sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
        text = sourceView->getContent();
        tokenList = lexSourceUnit(makePlainSourceUnit(sourceView), pool, &sink);
        return SLANG_OK;
    }
};

/// Collects the paths of the `.slang` files in a directory, and of its subdirectories.
///
struct DirectoryVisitor : Path::Visitor
{
    String directoryPath;
    List<String> filePaths;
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

/// Append to `outFilePaths` the path of each `.slang` file that `path` names or, when
/// `path` is a directory, holds at any depth.
///
static void collectSlangFilePaths(const String& path, List<String>& outFilePaths)
{
    SlangPathType pathType;
    if (SLANG_FAILED(Path::getPathType(path, &pathType)))
        return;
    if (pathType == SLANG_PATH_TYPE_FILE)
    {
        outFilePaths.add(path);
        return;
    }

    DirectoryVisitor visitor;
    visitor.directoryPath = path;
    Path::find(path, nullptr, &visitor);
    outFilePaths.addRange(visitor.filePaths);
    for (const String& subdirectoryPath : visitor.subdirectoryPaths)
        collectSlangFilePaths(subdirectoryPath, outFilePaths);
}

/// Does the token list of `file` reproduce the text of `file`?
///
static bool doesTokenListReproduceText(const LexedFile& file)
{
    // The lexemes of a token stand in the order of its leading trivia, its raw lexeme,
    // and its trailing trivia, and the tokens stand in the order of the list. Each lexeme
    // must begin where the one before it ended, and have the bytes of the text there.
    //
    const UnownedStringSlice text = file.text;
    Index offset = 0;
    auto doesLexemeFollow = [&](UnownedStringSlice spelling)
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
            if (!doesLexemeFollow(trivia.getSpelling()))
                return false;
        }
        if (!doesLexemeFollow(token.getSpelling()))
            return false;
        for (const Lexeme trivia : token.getTrailingTrivia())
        {
            if (!doesLexemeFollow(trivia.getSpelling()))
                return false;
        }
    }
    return offset == text.getLength();
}

/// Run the mode `-check-lexer` on the paths `paths`. Returns the exit code of the tool.
///
static int checkLexer(const List<String>& paths)
{
    List<String> filePaths;
    for (const String& path : paths)
        collectSlangFilePaths(path, filePaths);

    Index failureCount = 0;
    for (const String& filePath : filePaths)
    {
        LexedFile file;
        if (SLANG_FAILED(file.load(filePath)))
        {
            fprintf(stderr, "%s: cannot read the file\n", filePath.getBuffer());
            ++failureCount;
            continue;
        }

        const List<Token>& tokens = file.tokenList.tokens;
        const bool doesListEndWithEndOfSourceUnit =
            tokens.getCount() > 0 && tokens.getLast().getKind() == LexemeKind::EndOfSourceUnit;
        if (!doesListEndWithEndOfSourceUnit || !doesTokenListReproduceText(file))
        {
            fprintf(
                stderr,
                "%s: the token list does not reproduce the file\n",
                filePath.getBuffer());
            ++failureCount;
        }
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
    if (SLANG_FAILED(file.load(path)))
    {
        fprintf(stderr, "%s: cannot read the file\n", path.getBuffer());
        return 1;
    }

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

int main(int argc, char** argv)
{
    static const char kUsage[] = "usage: slang-remastered-dump -tokens [-trivia] <file>\n"
                                 "       slang-remastered-dump -check-lexer <path>...\n";

    List<String> arguments;
    for (int argumentIndex = 1; argumentIndex < argc; ++argumentIndex)
        arguments.add(String(argv[argumentIndex]));
    if (arguments.getCount() < 2)
    {
        fputs(kUsage, stderr);
        return 2;
    }

    const String mode = arguments[0];
    arguments.removeAt(0);
    if (mode == "-check-lexer")
        return checkLexer(arguments);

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

    fputs(kUsage, stderr);
    return 2;
}
