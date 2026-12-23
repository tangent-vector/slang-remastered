// slang-remastered-diagnostics.cpp
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

#include "slang/slang-diagnostic-infos.h"

//
// This file defines the two member functions of each struct that
// `slang-remastered-diagnostics.h` declares. `DiagnosticSink::diagnose` calls both for the
// struct that it is given:
//
// - `getInfo()` returns the `DiagnosticInfo` object of the diagnostic. The sink works out
//   from that object the severity with which it reports the diagnostic, because an option
//   of the compiler can turn a warning off, or into an error.
// - `toGenericDiagnostic()` returns the diagnostic in the form that the sink renders: a
//   `GenericDiagnostic`, which holds the code, the severity, and the message of the
//   diagnostic, with the source range and the message of each of its spans and of each of
//   its notes.
//
// The build generates both functions for each struct from the definition of its
// diagnostic. `slang-remastered-diagnostics.lua` supplies the C++ expression for each
// source range and for the text of each message, in terms of the fields of the struct, and
// the template below arranges those expressions into the statements that fill in a
// `GenericDiagnostic`.
//

namespace SlangRemastered
{

using Slang::DiagnosticNote;
using Slang::DiagnosticSpan;
using Slang::Severity;
using Slang::StringBuilder;

namespace Diagnostics
{

/// Add a span with the given source range and message to `spans`.
///
/// Adds nothing when `range` holds no valid location, which is how the code that reports a
/// diagnostic leaves a span out.
///
static void addSpanIfRangeIsValid(
    List<DiagnosticSpan>& spans,
    const SourceRange& range,
    const String& message)
{
    if (!range.begin.isValid())
        return;

    DiagnosticSpan span;
    span.range = range;
    span.message = message;
    spans.add(span);
}

#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang-remastered/front-end/slang-remastered-diagnostics.lua")
% local severity_module = require("source/slang/slang-rich-diagnostics.h.lua")
% local item = lua_module.nested_struct_variable_name
% for _, description in ipairs(lua_module.getStructDescriptions()) do
%     local diagnostic = description.diagnostic
%     local rangeExpr = function(span_or_note)
%         return lua_module.getRangeExpr(description, span_or_note)
%     end
%     local messageExpr = function(message_parts)
%         return lua_module.getMessageExpr(description, message_parts)
%     end
%
%     -- A variadic span or note stands for one span or note for each element
%     -- of its list of nested structs, so the statements for it are the body
%     -- of a loop over that list. `beginItemsOf` opens the loop for a span or
%     -- a note that is variadic, and `endItemsOf` closes it.
%     local beginItemsOf = function(span_or_note)
%         local nested_struct = lua_module.getNestedStruct(description, span_or_note)
%         if nested_struct then
    for (const auto& $(item) : $(nested_struct.list_name))
    {
%         end
%     end
%     local endItemsOf = function(span_or_note)
%         if span_or_note.variadic then
    }
%         end
%     end
const DiagnosticInfo* $(description.class_name)::getInfo()
{
    return &Slang::Diagnostics::$(description.info_object_name);
}

GenericDiagnostic $(description.class_name)::toGenericDiagnostic() const
{
    GenericDiagnostic result;
    result.code = $(diagnostic.code);
    result.severity = $(severity_module.getSeverityEnum(diagnostic.severity));
    result.message = $(messageExpr(diagnostic.message_parts));
%     -- A diagnostic whose definition has no primary span has no location,
%     -- and the primary span of `result` then stays as its constructor made
%     -- it: without a valid location, and with an empty message.
%     if diagnostic.primary_span then
    result.primarySpan.range = $(rangeExpr(diagnostic.primary_span));
    result.primarySpan.message = $(messageExpr(diagnostic.primary_span.message_parts));
%     end
%     for _, span in ipairs(diagnostic.secondary_spans) do
%         beginItemsOf(span)
    addSpanIfRangeIsValid(result.secondarySpans, $(rangeExpr(span)), $(messageExpr(span.message_parts)));
%         endItemsOf(span)
%     end
%     for _, note in ipairs(diagnostic.notes) do
%         beginItemsOf(note)
    if ($(rangeExpr(note)).begin.isValid())
    {
        DiagnosticNote note;
        note.message = $(messageExpr(note.message_parts));
%         -- The first span of a note gives the note its location, and the
%         -- message of that span labels the location.
        note.span.range = $(rangeExpr(note));
        note.span.message = $(messageExpr(note.primary_span_message_parts));
%         for _, span in ipairs(note.spans or {}) do
        addSpanIfRangeIsValid(note.secondarySpans, $(rangeExpr(span)), $(messageExpr(span.message_parts)));
%         end
        result.notes.add(note);
    }
%         endItemsOf(note)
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
