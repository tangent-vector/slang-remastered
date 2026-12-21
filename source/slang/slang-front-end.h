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

/// A description of the front end that a library holds.
///
struct FrontEndDesc
{
    /// The name that identifies the front end, such as `legacy`.
    ///
    /// The name is an ASCII string in lower case, with static storage duration.
    /// Different front ends have different names.
    ///
    const char* name;
};

/// Get the description of the front end that this library holds.
///
/// The returned description is the same for every call, and remains valid for as long as the
/// library is loaded.
///
const FrontEndDesc& getFrontEndDesc();

} // namespace Slang
