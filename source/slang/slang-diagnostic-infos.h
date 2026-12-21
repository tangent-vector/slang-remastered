// slang-diagnostic-infos.h
#pragma once

///
/// This file declares the `DiagnosticInfo` object of each diagnostic that
/// `slang-diagnostics.lua` defines.
///
/// This file includes `compiler-core/slang-diagnostic-sink.h` and the
/// declarations that the build generates for this file, and it must not
/// include a header of `source/slang`. Including this file therefore does not
/// make a translation unit depend on any other header of `source/slang`, and
/// in particular not on the headers of the AST in `source/slang/ast`. Code
/// that is built without the headers of the AST can then give a diagnostic
/// the code, the severity, and the name that the rest of the compiler gives
/// it, by passing the object of the diagnostic wherever `DiagnosticSink`
/// takes a `DiagnosticInfo`.
///
/// A target whose code includes this file needs two things from the build:
///
/// - The generated declarations, which are in
///   `slang-diagnostic-infos.h.fiddle`. The target needs the include
///   directory of the target `slang-fiddle-output`, and it has to depend on
///   that target, directly or through a library that it links, so that the
///   build generates the declarations before it compiles the target.
/// - The definitions of the objects, which are in
///   `slang-diagnostic-infos.cpp`. A shared slang library does not export the
///   objects, so the build of a binary that links one has to compile that
///   file into the binary as well. The binary then holds its own copy of each
///   object, and a pointer to that copy is not equal to a pointer to the copy
///   in the slang library.
///
/// The `messageFormat` of each object is the message of the diagnostic as
/// `slang-diagnostics.lua` writes it, with each interpolation, such as `~path`
/// or `~returnType:Type`, still in place. `DiagnosticSink::diagnose(pos, info,
/// args...)`, with or without `args`, does not replace an interpolation with
/// an argument: it writes the interpolation into the text as it stands, and
/// it reports no error. The comment above the declaration of each object says
/// whether the message has interpolations. That function also writes the
/// message alone: it writes none of the messages of the spans and of the
/// notes of the diagnostic. This file does not provide a way to emit a
/// diagnostic with its interpolations replaced, or with its spans and its
/// notes.
///

#include "compiler-core/slang-diagnostic-sink.h"

namespace Slang
{
namespace Diagnostics
{

///
/// The name of each object is the name of its diagnostic in lowerCamelCase,
/// followed by `Info`. For example, `breakOutsideLoopInfo` is the object of
/// the diagnostic `break-outside-loop`.
///

#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang/slang-rich-diagnostics.h.lua")
% for _, diagnostic in ipairs(lua_module.getDiagnostics()) do
%     local interpolations_note = "message has no interpolations"
%     if lua_module.doesMessageHaveInterpolations(diagnostic) then
%         interpolations_note = "message has interpolations"
%     end
// $(diagnostic.severity): $(diagnostic.name) ($(diagnostic.code)), $(interpolations_note)
extern const DiagnosticInfo $(lua_module.getInfoObjectName(diagnostic.name));
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-diagnostic-infos.h.fiddle"
#endif // FIDDLE END

} // namespace Diagnostics
} // namespace Slang
