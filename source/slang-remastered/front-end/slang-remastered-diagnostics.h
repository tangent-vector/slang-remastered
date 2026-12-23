// slang-remastered-diagnostics.h
#pragma once

///
/// This file declares the diagnostic structs of the remastered front end.
///
/// A *diagnostic struct* is a struct that the build generates from one diagnostic
/// definition of `source/slang/slang-diagnostics.lua`. The diagnostic structs of this file
/// are those of the namespace `SlangRemastered::Diagnostics`, with one struct for each
/// definition. Such a struct holds what the code that reports the diagnostic supplies: the
/// text that each message of the diagnostic shows in place of its interpolations, and the
/// source range of each of its locations. The struct of a diagnostic has the name of the
/// diagnostic in UpperCamelCase: `UnknownLanguageVersion` is the struct of
/// `unknown-language-version`.
///
/// The rest of the compiler has a diagnostic struct of the same name for each definition,
/// in the namespace `Slang::Diagnostics`, which `source/slang/slang-rich-diagnostics.h`
/// declares. Such a struct holds a pointer to an AST node or to an IR instruction for each
/// parameter and each location to which its definition gives such a type, and that header
/// includes a header of the AST, which the front end does not use.
///
/// A struct of this file has no member functions yet. `DiagnosticSink::diagnose` calls the
/// member functions `toGenericDiagnostic()` and `getInfo()` of the struct that it takes, so
/// it does not accept a struct of this file.
///
/// # Fields
///
/// The fields of a struct follow from the definition of its diagnostic. The rules below
/// use three terms for the parts of a definition:
///
/// - A *location* is a name that the `loc` of a span gives, such as `location` in
///   `span { loc = "location" }`.
/// - An *interpolation* is a part of a message that names a parameter or a location, as
///   `~version` does. It can name a member of that parameter or location as well, as
///   `~expr.type` does.
/// - A *parameter* is a name that an interpolation gives and that is not a location.
///
/// The fields are of two kinds:
///
/// - A *range field* is a `SourceRange` that holds a location of the diagnostic. A struct
///   has one range field for each location, and the field has the name of the location.
/// - A *text field* is a `String` that holds the text that a message shows in place of an
///   interpolation. Two interpolations share one text field when they name the same
///   parameter or location, and the same member of it or no member. The name of a text
///   field follows from what its interpolations name:
///   - The text field of a parameter has the name of the parameter: `version` for
///     `~version`.
///   - The text field of a location has the name of the location with the suffix `Text`,
///     because the range field has the name itself. For
///     `"function '~function' already has a body"` with `span { loc = "function:Decl" }`,
///     the range field is `function`, and the text field is `functionText`.
///   - The text field of a member has the name of the parameter or location, followed by
///     the name of the member with its first letter in upper case: `exprType` for
///     `~expr.type`.
///
/// A definition can give a parameter or a location a type, such as `Decl` in the example
/// above. The type does not change the fields of a struct: the front end has no types of
/// its own yet for the things that a diagnostic is about, so the code that reports a
/// diagnostic supplies the text and the source range of each one.
///
/// A field that the code leaves out keeps its default: a text field is empty, and a range
/// field holds no valid location.
///
/// The build stops with an error for a definition of any of the following kinds:
///
/// - The rules above give two fields of one struct the same name. Beside the location
///   `function` of the example above, a parameter `functionText` is such a case, and so is
///   an interpolation of a member `text` of that location, because each would have the
///   text field `functionText` as well.
/// - The definition interpolates a member of a parameter and never the parameter itself,
///   as when `~decl:Decl.name` is its only interpolation that names `decl`.
/// - A message interpolates a member of a parameter or of a location that is a field of a
///   nested struct, and the message is not one of the messages of the variadic span or
///   note of that struct, which the section "Nested Structs" below names.
///
/// # Nested Structs
///
/// A variadic span or note of a definition stands for any number of spans or notes, and it
/// gives the name of a *nested struct*, as `cpp_name = "Candidate"` does. The struct of
/// the diagnostic declares a nested struct of that name, and a list of those nested
/// structs. The name of the list is the plural of the name of the nested struct, with its
/// first letter in lower case: `candidates` for `Candidate`. The code adds one element to
/// the list for each span or note that it wants.
///
/// A parameter or a location is a field of the nested struct when each use of it in the
/// definition is one of the following, and a field of the struct of the diagnostic
/// otherwise:
///
/// - The `loc` of the variadic span, or of the first span of the variadic note.
/// - An interpolation that names no member, in the message of the variadic span or in the
///   variadic note's own message.
///
/// An interpolation that names a member is not a use: its text field is in the struct
/// that has the parameter or the location. The messages of a variadic span or note, in
/// which a definition can interpolate a member of a field of the nested struct, are the
/// message of the variadic span, the variadic note's own message, and the message of the
/// first span of the variadic note.
///
/// # Order
///
/// A struct declares its members in the following order, which an initializer has to
/// follow:
///
/// - The text fields of the parameters come first.
/// - The fields of the locations follow. The text fields of a location come directly
///   after its range field.
/// - The nested structs come last, each directly before its list.
///
/// A nested struct declares its fields in the same order.
///
/// Within each of those groups, the members are in the order in which the definition first
/// gives them. That order is the *reading order* of the definition: the message of the
/// diagnostic comes first, then its first span, then its further spans, and then its
/// notes, each note directly before its own spans. The reading order differs from the
/// order in which the definition is written when the definition writes a note before a
/// span. The following list says what gives each member its place:
///
/// - A parameter has the place of the first interpolation that names it without a member.
/// - A location has the place of the first span that gives it.
/// - Among the text fields of one parameter or location, a text field has the place of
///   its first interpolation.
/// - A nested struct has the place of its variadic span or note.
///
/// The generated declarations themselves are in
/// `slang-remastered/front-end/slang-remastered-diagnostics.h.fiddle`, among the generated
/// files of the build.
///

#include "compiler-core/slang-source-loc.h"
#include "core/slang-basic.h"

namespace SlangRemastered
{

// The generated declarations name the following types without a qualifier.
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
struct $(description.struct_name)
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
};

% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/slang-remastered-diagnostics.h.fiddle"
#endif // FIDDLE END

} // namespace Diagnostics
} // namespace SlangRemastered
