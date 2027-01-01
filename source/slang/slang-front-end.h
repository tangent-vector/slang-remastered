// slang-front-end.h
#pragma once

///
/// A *front end* is the part of the compiler that turns the source code of a module into IR.
///
/// The compiler can be built as more than one library. Each library links the object files
/// of one front end, and all of them link the compiler's common objects, which
/// `source/slang/compiler.md` defines. A library *holds* the front end whose object files it
/// links.
///
/// This file declares the functions that the common objects call and that every library
/// defines for the front end that it holds. Each library has exactly one definition of each
/// of them, and that definition provides the service that this file documents.
///
/// These functions are not everything that the common objects call in a front end. The
/// common objects also call functions of the legacy front end directly, which the headers of
/// the legacy front end declare.
///

namespace Slang
{

class ASTBuilder;
class ModuleDecl;
class Scope;

/// A description of the front end that a library holds.
///
/// The description gives the name of the front end, and says what the common objects can
/// ask of it.
///
struct FrontEndDesc
{
    /// The name that identifies the front end, such as `legacy`.
    ///
    /// The name is an ASCII string in lower case, with static storage duration.
    /// Different front ends have different names.
    ///
    const char* name;

    /// Whether the front end reads the source files of a translation unit itself, when the
    /// common objects have it check the translation unit with `checkTranslationUnit()`.
    ///
    /// When this is false, the common objects preprocess and parse the source files first,
    /// with `preprocessSource()` and `parseSourceFile()`, and `checkTranslationUnit()`
    /// checks the declarations that the parser added to the module declaration.
    ///
    /// When this is true, the common objects call neither of those two functions for a
    /// translation unit, which has three consequences:
    ///
    /// - The library's definition of `checkTranslationUnit()` must set the language
    ///   version of the module declaration, which the common objects otherwise set from
    ///   the result of preprocessing.
    ///
    /// - The options of a compile request that steer preprocessing, such as macro
    ///   definitions and include paths, and the language version that the options give,
    ///   have an effect only where `checkTranslationUnit()` reads them itself.
    ///
    /// - The common objects fail a compile request that has the `PreprocessorOutput`
    ///   option, with the `front-end-has-no-preprocessor-output` diagnostic. The
    ///   `OutputIncludes` and `DumpAst` options have no effect.
    ///
    bool readsSourceWhenChecking = false;

    /// Whether the front end has builtin modules, such as the core module.
    ///
    /// When this is false, the compiler loads no builtin module into a global session that
    /// it creates.
    ///
    bool hasBuiltinModules = false;
};

/// Get the description of the front end that this library holds.
///
/// The returned description is the same for every call, and remains valid for as long as the
/// library is loaded.
///
const FrontEndDesc& getFrontEndDesc();

/// Create the base-language module of a global session, and make it the container
/// declaration of a scope.
///
/// The base-language module contains the declarations that a front end makes visible in
/// every module without an `import`, and that no source code declares. A front end that has
/// no such declarations adds none.
///
/// The module also makes the base types available to the common objects. The common objects
/// ask the AST builder of a global session for base types, such as `void` and `int`, and the
/// AST builder hands out a base type only once a declaration of that base type is registered
/// with it, by `SharedASTBuilder::registerBuiltinDecl()`. A front end whose builtin modules
/// register those declarations has nothing to add here. Every other front end gives the
/// base-language module a declaration of each base type, and registers it.
///
/// `astBuilder` is an AST builder of the global session, and the function can get the
/// global session from it. `scope` is the scope through which the lookups of that global
/// session reach the module.
///
/// Creates the module with `astBuilder`, gives it the front end's declarations, and makes it
/// the container declaration of `scope`, in place of any container declaration that `scope`
/// had, so that a lookup that searches `scope` finds the members of the module. Returns the
/// module.
///
ModuleDecl* createBaseLanguageModuleInScope(ASTBuilder* astBuilder, Scope* scope);

} // namespace Slang
