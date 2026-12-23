// slang-remastered-diagnostics.cpp
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// This file defines the two member functions of each diagnostic struct that
// `slang-remastered-diagnostics.h` declares, `getInfo()` and `toGenericDiagnostic()`. The
// comment at the top of that header says what each returns.
//
// The build generates both functions for each struct from the definition of its
// diagnostic. `slang-remastered-diagnostics.lua` supplies the C++ expression for each
// source range and for the text of each message, in terms of the fields of the struct, and
// the text template below arranges those expressions into the statements that fill in a
// `GenericDiagnostic`. `front-end.md` says what a text template is. The statements call
// the three functions that this file defines before the template, which hold what the
// statements share. `isSet` is the one place that tests whether a range field is set.
//

namespace SlangRemastered
{
namespace Diagnostics
{

/// Is a range field set?
///
/// The comment at the top of `slang-remastered-diagnostics.h` defines the term: a range
/// field is set when it begins at a valid location. A range field that the code that
/// reports a diagnostic leaves out neither begins nor ends at a valid location, so the
/// function tests the beginning only.
///
static bool isSet(const SourceRange& range)
{
    return range.begin.isValid();
}

/// Add a span with the given source range and message to the end of `spans`, whether or
/// not `range` is set.
///
static void addSpan(List<DiagnosticSpan>& spans, const SourceRange& range, const String& message)
{
    DiagnosticSpan span;
    span.range = range;
    span.message = message;
    spans.add(span);
}

/// Add a span with the given source range and message to `spans` if `range` is set.
///
static void addSpanIfRangeIsSet(
    List<DiagnosticSpan>& spans,
    const SourceRange& range,
    const String& message)
{
    if (!isSet(range))
        return;

    addSpan(spans, range, message);
}

#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang-remastered/front-end/slang-remastered-diagnostics.lua")
% -- The name of the C++ variable that holds one element of a list of nested structs.
% local nested_struct_variable_name = lua_module.nested_struct_variable_name
% for _, description in ipairs(lua_module.getStructDescriptions()) do
%     local diagnostic = description.diagnostic
%     -- The two functions below supply `description` to the functions of the module that
%     -- return the C++ expression for a range or for a message of this diagnostic.
%     local getRangeExpr = function(span_or_note)
%         return lua_module.getRangeExpr(description, span_or_note)
%     end
%     local getMessageExpr = function(message_parts)
%         return lua_module.getMessageExpr(description, message_parts)
%     end
%
const DiagnosticInfo* $(description.struct_name)::getInfo()
{
    return &DiagnosticInfos::$(description.info_object_name);
}

GenericDiagnostic $(description.struct_name)::toGenericDiagnostic() const
{
    GenericDiagnostic result;
    result.code = $(diagnostic.code);
    result.severity = $(description.severity_expr);
    result.message = $(getMessageExpr(diagnostic.message_parts));
%     -- A diagnostic whose definition has no span has no location, and the
%     -- primary span of `result` then stays as its constructor made it:
%     -- without a valid location, and with an empty message.
%     if diagnostic.primary_span then
    result.primarySpan.range = $(getRangeExpr(diagnostic.primary_span));
    result.primarySpan.message = $(getMessageExpr(diagnostic.primary_span.message_parts));
%     end
%
%     --
%     -- A variadic span or note stands for one span or note for each element
%     -- of its list of nested structs, so the statement for it is the body of
%     -- a C++ loop over that list. The code that reports the diagnostic chose
%     -- each element by adding it, so that loop gives a span or a note for
%     -- each element, whether or not the range field of the element is set. A
%     -- secondary span or a note that is not variadic has no such list, and the
%     -- code leaves it out by leaving its range field out, so the statement for
%     -- it depends on that field. The template writes one form or the other below.
%     --
%
%     for _, span in ipairs(diagnostic.secondary_spans) do
%         local nested_struct = lua_module.getNestedStruct(description, span)
%         if nested_struct then
%             -- The span is variadic, so the loop below adds one span per element of its list.
    for (const auto& $(nested_struct_variable_name) : this->$(nested_struct.list_name))
        addSpan(result.secondarySpans, $(getRangeExpr(span)), $(getMessageExpr(span.message_parts)));
%         else
%             -- The span is not variadic, so the call below adds it when its range field is set.
    addSpanIfRangeIsSet(result.secondarySpans, $(getRangeExpr(span)), $(getMessageExpr(span.message_parts)));
%         end
%     end
%     for _, note in ipairs(diagnostic.notes) do
%         -- The block below builds one note. For a variadic note it is the body of a loop
%         -- over the list, and for a note that is not variadic it is the body of an `if`
%         -- statement that tests the range field of the note's location.
%         local nested_struct = lua_module.getNestedStruct(description, note)
%         if nested_struct then
    for (const auto& $(nested_struct_variable_name) : this->$(nested_struct.list_name))
%         else
    if (isSet($(getRangeExpr(note))))
%         end
    {
        DiagnosticNote resultNote;
        resultNote.message = $(getMessageExpr(note.message_parts));
%         -- The primary span of a note gives the note its location, and the
%         -- message of that span labels the location.
        resultNote.span.range = $(getRangeExpr(note));
        resultNote.span.message = $(getMessageExpr(note.primary_span_message_parts));
%         -- `source/slang/slang-diagnostics-helpers.lua` makes a nested struct only for a
%         -- variadic secondary span of a definition and for a variadic note, so the
%         -- statement for a secondary span of a note is the one for a span that is not
%         -- variadic. The location of such a span belongs to the struct of the
%         -- diagnostic, as `# Nested Structs` of the header says, so the notes of the
%         -- list of a variadic note all get the same secondary spans.
%         for _, span in ipairs(note.spans or {}) do
        addSpanIfRangeIsSet(resultNote.secondarySpans, $(getRangeExpr(span)), $(getMessageExpr(span.message_parts)));
%         end
        result.notes.add(resultNote);
    }
%     end
    return result;
}

% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/slang-remastered-diagnostics.cpp.fiddle"
#endif // FIDDLE END

} // namespace Diagnostics
} // namespace SlangRemastered
