// slang-remastered-compile-scope.cpp
#include "slang-remastered/front-end/checker/slang-remastered-compile-scope.h"

//
// This file defines the lifetime of a compile scope: what it creates when it begins,
// and what it frees when it ends. The arena frees what stands in it, and the compile
// scope frees the records of the syntax of its modules itself, because each of them
// is an object of the heap.
//

namespace SlangRemastered
{

namespace
{

/// The size of each block of memory that the arena of a compile scope takes from the
/// heap. A syntax node, a declaration or a value is far smaller than a block.
///
const size_t kCompileScopeArenaBlockSize = 64 * 1024;

} // namespace

CompileScope::CompileScope()
    : arena(kCompileScopeArenaBlockSize), values(arena)
{
}

CompileScope::~CompileScope()
{
    for (ModuleSyntax* moduleSyntax : m_moduleSyntaxes)
        delete moduleSyntax;
}

ModuleSyntax* CompileScope::addModuleSyntax()
{
    // The syntax trees of a module refer to its token lists by address, and bindings
    // refer to the trees, so the record of a module has an address of its own that
    // stays the same when the compile adds the record of another module.
    //
    ModuleSyntax* moduleSyntax = new ModuleSyntax();
    m_moduleSyntaxes.add(moduleSyntax);
    return moduleSyntax;
}

} // namespace SlangRemastered
