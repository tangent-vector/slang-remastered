// slang-remastered-diagnostics.h
#pragma once

///
/// This file declares the diagnostic structs of the remastered front end, through which
/// the front end reports diagnostics.
///
/// A *diagnostic struct* holds what the code that reports a diagnostic knows about it: the
/// text that the messages of the diagnostic show, and the source range of each of its
/// locations. The build generates one struct for each diagnostic that
/// `source/slang/slang-diagnostics.lua` defines. The struct of a diagnostic has the name of
/// the diagnostic in UpperCamelCase: `UnknownLanguageVersion` is the struct of
/// `unknown-language-version`. Code of the front end reports a diagnostic by filling in a
/// struct and passing it to `DiagnosticSink::diagnose`:
///
/// ```cpp
/// sink->diagnose(Diagnostics::UnknownLanguageVersion{.version = "2099", .location = range});
/// ```
///
/// The sink then writes the code, the severity, and the messages that the definition gives
/// the diagnostic.
///
/// The rest of the compiler has a struct of the same name for each definition, which
/// `source/slang/slang-rich-diagnostics.h` declares. Such a struct holds pointers to AST
/// nodes and to IR instructions, which the front end does not use. The build generates
/// both structs from one definition, so a diagnostic has the same code and the same
/// wording through either struct.
///
/// The fields of a struct follow from the definition of its diagnostic, and they are of
/// two kinds:
///
/// - A *range field* is a `SourceRange` that holds a location of the diagnostic. A struct
///   has one range field for each location that the definition names, such as `location`
///   in `span { loc = "location" }`, and the field has the name of the location.
/// - A *text field* is a `String` that holds the text that a message shows in place of an
///   interpolation. A struct has one text field for each parameter and for each member of
///   a parameter that a message of the definition interpolates:
///   - The text field of `~version` is `version`.
///   - The text field of `~expr.type` is `exprType`.
///   - A definition can use one name for a location and in an interpolation, as in
///     `"function '~function' already has a body"` with `span { loc = "function:Decl" }`.
///     The range field is then `function`, and the text field is `functionText`.
///
/// A definition can give a parameter or a location a type, such as `Decl` in the example
/// above. The type does not change the fields of a struct: the front end has no types of
/// its own yet for the things that a diagnostic is about, so the code that reports a
/// diagnostic supplies the text and the source range of each one.
///
/// The fields for the parameters come first, in the order in which the messages first
/// interpolate them, and the fields for the locations follow, in the order in which the
/// definition first names them. The text fields that belong to a location come directly
/// after its range field. The generated declarations are in
/// `slang-remastered/front-end/slang-remastered-diagnostics.h.fiddle`, in the build
/// directory.
///
/// A field that the code leaves out keeps its default: a text field is empty, and a range
/// field holds no valid location. `toGenericDiagnostic()` leaves out each secondary span
/// and each note whose range field holds no valid location, so the code reports a
/// diagnostic without one of them by leaving that range field out.
///
/// A variadic span or note of a definition stands for any number of spans or notes. The
/// struct has a nested struct for it, which holds the fields that only that span or note
/// uses, and a list of those nested structs. The code adds one element to the list for
/// each span or note that it wants.
///
/// `getInfo()` returns the `DiagnosticInfo` object of the diagnostic, which
/// `source/slang/slang-diagnostic-infos.h` declares. A binary that links the front end
/// therefore needs the definitions of those objects, and the comment at the top of that
/// header says where they come from.
///

#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-rich-diagnostics-render.h"
#include "compiler-core/slang-source-loc.h"
#include "core/slang-basic.h"

namespace SlangRemastered
{

using Slang::DiagnosticInfo;
using Slang::GenericDiagnostic;
using Slang::List;
using Slang::SourceRange;
using Slang::String;

namespace Diagnostics
{

#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang-remastered/front-end/slang-remastered-diagnostics.lua")
% for _, description in ipairs(lua_module.getStructDescriptions()) do
%     local diagnostic = description.diagnostic
// $(diagnostic.severity): $(diagnostic.name) ($(diagnostic.code))
struct $(description.class_name)
{
%     for _, field in ipairs(description.fields) do
    $(field.cpp_type) $(field.name) = {};
%     end
%     for _, nested_struct in ipairs(description.nested_structs) do

    struct $(nested_struct.struct_name)
    {
%         for _, field in ipairs(nested_struct.fields) do
        $(field.cpp_type) $(field.name) = {};
%         end
    };
    List<$(nested_struct.struct_name)> $(nested_struct.list_name) = {};
%     end

    GenericDiagnostic toGenericDiagnostic() const;
    static const DiagnosticInfo* getInfo();
};

% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/slang-remastered-diagnostics.h.fiddle"
#endif // FIDDLE END

} // namespace Diagnostics
} // namespace SlangRemastered
