// slang-remastered-diagnostics.h
#pragma once

///
/// This file declares the diagnostic structs of the remastered front end.
///
/// A *diagnostic struct* is a struct that the build generates from one diagnostic
/// definition of `source/slang/slang-diagnostics.lua`. The diagnostic structs of this file
/// are those of the namespace `SlangRemastered::Diagnostics`. The file has one struct for
/// each definition, whether or not the front end reports its diagnostic, so that no list
/// of the diagnostics of the front end has to be kept. Such a struct holds what the code
/// that reports the diagnostic supplies: the text that each message of the diagnostic
/// shows in place of its interpolations, and the source range of each of its locations.
/// The struct of a diagnostic has the name of the diagnostic in UpperCamelCase:
/// `UnknownLanguageVersion` is the struct of `unknown-language-version`.
///
/// The rest of the compiler has a diagnostic struct of the same name for each definition,
/// in the namespace `Diagnostics` of `Slang`, which `source/slang/slang-rich-diagnostics.h`
/// declares. Such a struct holds a pointer to an AST node or to an IR instruction for each
/// parameter and each location to which its definition gives the type of one, such as
/// `Decl`, and that header includes a header of the AST, which the front end does not use.
///
/// Code reports a diagnostic by filling in its struct and passing the struct to
/// `DiagnosticSink::diagnose`:
///
/// ```cpp
/// sink->diagnose(Diagnostics::UnknownLanguageVersion{.version = "2099", .location = range});
/// ```
///
/// `DiagnosticSink::diagnose` calls the two member functions that each struct has:
///
/// - `toGenericDiagnostic()` returns the diagnostic in the form in which a sink takes it:
///   the code and the severity that the definition gives the diagnostic, and its
///   messages, with the text of a text field in place of each interpolation. The section
///   `# Spans and Notes` says which spans and which notes the result holds.
/// - `getInfo()` returns the `DiagnosticInfo` object of the diagnostic, which
///   `source/slang/slang-diagnostic-infos.h` declares. A binary that links the front end
///   therefore needs the definitions of those objects, and the comment at the top of that
///   header says where they come from.
///
/// # Fields
///
/// The fields of a struct follow from the definition of its diagnostic. `docs/diagnostics.md`
/// describes the messages, the spans, and the notes of a definition. The first span of a
/// definition or of a note is its *primary span*, and its other spans are its *secondary
/// spans*. The rules below use three more terms for the parts of a definition:
///
/// - An *interpolation* is a part of a message that begins with `~` and a name, as
///   `~version` does, and it *names* whatever has that name. It can name a member of
///   what it names as well, as `~expr.type` does.
/// - A *location* is what a span marks in the source text. The `loc` of the span gives
///   the location its name, as `span { loc = "location" }` does.
/// - A *parameter* is what an interpolation names that is not a location.
///
/// The fields are of two kinds:
///
/// - A *range field* is a `SourceRange` that holds the source range of a location. A
///   struct has one range field for each location that belongs to it, in the sense of
///   `# Nested Structs`, and the field has the name of the location. The field holds a
///   range, and not one source location, because a span marks a range of source text.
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
/// field holds no valid location. A range field is *set* when it begins at a valid
/// location, so a range field that the code leaves out is not set.
///
/// # Nested Structs
///
/// A *variadic* span or note, which a definition writes with `variadic_span` or
/// `variadic_note`, stands for any number of spans or notes, and it gives the name of a
/// *nested struct*, as `cpp_name = "Candidate"` does. The struct of
/// the diagnostic declares a nested struct of that name, and a list of those nested
/// structs. The name of the list is the plural of the name of the nested struct, with its
/// first letter in lower case: `candidates` for `Candidate`. The code adds one element to
/// the list for each span or note that it wants.
///
/// A parameter or a location *belongs to* the struct that declares the fields for it. It
/// belongs to the nested struct of a variadic span or note when each use of it in the
/// definition is one of the following, and to the struct of the diagnostic otherwise:
///
/// - The `loc` of that variadic span, or of the primary span of that variadic note
/// - An interpolation that names no member, in the message of that variadic span or in
///   that variadic note's own message
///
/// An interpolation that names a member is not a use: its text field is in the struct
/// to which the parameter or the location belongs. Every other use is a use outside the
/// nested struct, including an interpolation in the message of the primary span of a
/// variadic note, and the `loc` or the message of a secondary span of the note.
///
/// # Spans and Notes
///
/// `toGenericDiagnostic()` gives its result the spans and the notes of the definition by
/// the following rules:
///
/// - The primary span of the result has the range of the range field of its location,
///   whether or not that field is set. A definition with no span gives it no valid location.
/// - A secondary span that is not variadic, or a note that is not variadic, is in the
///   result only when the range field of its location is set, so the code reports a
///   diagnostic without that span or note by leaving the range field out. The location of
///   a note is the location of its primary span.
/// - A variadic span or note gives the result one span or one note for each element of
///   its list, whether or not the range field of the element is set, because the code
///   chose each element by adding it.
///
/// The secondary spans of the result are in the order in which the definition writes
/// them, and so are its notes. The spans or the notes of one list are in the order of the
/// list.
///
/// # Order
///
/// A struct declares its fields, its nested structs, and its lists in the following
/// order, which an initializer has to follow:
///
/// - The text fields of the parameters come first.
/// - The fields of the locations follow. The text fields of a location come directly
///   after its range field.
/// - The nested structs come last, each directly before its list.
///
/// A nested struct declares its fields in the same order. An initializer that names each
/// field, as `{.version = text, .location = range}` does for `UnknownLanguageVersion`,
/// keeps its meaning when a change to the definition adds a field.
///
/// The *reading order* of a definition is an order of its parts: the message of the
/// diagnostic comes first, then its primary span, then its secondary spans, and then its
/// notes, each note directly before its own spans. The reading order differs from the
/// order in which the definition is written when the definition writes a note before a
/// span. The parameters, the locations, and the nested structs of a struct are each in
/// the order of their places in the reading order, and so are the text fields of one
/// parameter or location. The places are as follows:
///
/// - A parameter has the place of the first interpolation that names it without a member.
/// - A location has the place of the first span that marks it.
/// - A text field has the place of its first interpolation.
/// - A nested struct has the place of its variadic span or note.
///
/// The text template at the end of this file generates the declarations, and
/// `front-end.md` in this directory describes text templates. The generated declarations
/// themselves are in `slang-remastered/front-end/slang-remastered-diagnostics.h.fiddle`,
/// among the generated files of the build.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-source-loc-names.h"

namespace SlangRemastered
{
namespace Diagnostics
{

#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang-remastered/front-end/slang-remastered-diagnostics.lua")
% for _, description in ipairs(lua_module.getStructDescriptions()) do
%     local diagnostic = description.diagnostic
%     -- The comment below lets a reader of the generated file find the definition of a struct.
// $(diagnostic.severity): $(diagnostic.name) ($(diagnostic.code))
struct $(description.struct_name)
{
%     -- Each field and each list has the initializer `= {}`, so a field that an initializer
%     -- of the struct leaves out has its documented default, and such a list is empty.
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
