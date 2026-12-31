// slang-remastered-tool-support.cpp
#include "slang-remastered/tool-support/slang-remastered-tool-support.h"

//
// This file implements what the command-line tools of the remastered front end share.
// Each function is a few calls of `source/core/`, which reads files and lists
// directories, and of the C library, which writes to the standard streams.
//

#include "core/slang-io.h"

#include <stdio.h>

namespace SlangRemastered
{

SlangResult LoadedSourceFile::load(const String& path)
{
    // We give the source manager the bytes of the file as they are. The source manager
    // decodes a file that it judges to be in an encoding other than UTF-8, and
    // `File::readAllText` would decode the file a first time before that.
    //
    List<unsigned char> bytes;
    SLANG_RETURN_ON_FAIL(Slang::File::readAllBytes(path, bytes));
    const String contents(
        UnownedStringSlice((const char*)bytes.getBuffer(), size_t(bytes.getCount())));

    sourceManager.initialize(nullptr, nullptr);
    sink.init(&sourceManager, nullptr);
    SourceFile* sourceFile =
        sourceManager.createSourceFileWithString(Slang::PathInfo::makePath(path), contents);
    sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
    return SLANG_OK;
}

namespace
{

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

} // namespace

bool collectSourceFilePaths(const String& path, List<String>& outFilePaths)
{
    SlangPathType pathType;
    if (SLANG_FAILED(Slang::Path::getPathType(path, &pathType)))
        return false;
    if (pathType == SLANG_PATH_TYPE_FILE)
    {
        outFilePaths.add(path);
        return true;
    }

    // The visitor collects the entries of one directory. A directory whose entries
    // cannot be listed makes the whole path fail, because the caller would otherwise
    // take it for a directory without source files.
    //
    DirectoryVisitor visitor;
    visitor.directoryPath = path;
    if (SLANG_FAILED(Slang::Path::find(path, nullptr, &visitor)))
        return false;
    outFilePaths.addRange(visitor.filePaths);

    // We then visit each subdirectory in turn. A subdirectory that fails makes the
    // whole path fail as well, and we still visit the others, so that the caller gets
    // every file that can be found.
    //
    bool wasEverySubdirectoryListed = true;
    for (const String& subdirectoryPath : visitor.subdirectoryPaths)
    {
        if (!collectSourceFilePaths(subdirectoryPath, outFilePaths))
            wasEverySubdirectoryListed = false;
    }
    return wasEverySubdirectoryListed;
}

Index collectSourceFilePathsOfEach(const List<String>& paths, List<String>& outFilePaths)
{
    Index failedPathCount = 0;
    for (const String& path : paths)
    {
        if (collectSourceFilePaths(path, outFilePaths))
            continue;
        fprintf(stderr, "%s: cannot find the source files of the path\n", path.getBuffer());
        ++failedPathCount;
    }
    return failedPathCount;
}

void writeDiagnostics(const DiagnosticSink& sink)
{
    fwrite(sink.outputBuffer.getBuffer(), 1, size_t(sink.outputBuffer.getLength()), stderr);
}

void writeDumpAndDiagnostics(const StringBuilder& dump, const DiagnosticSink& sink)
{
    fwrite(dump.getBuffer(), 1, size_t(dump.getLength()), stdout);
    writeDiagnostics(sink);
}

} // namespace SlangRemastered
