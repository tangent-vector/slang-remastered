// slang-diagnostic-infos.cpp
#include "slang-diagnostic-infos.h"

//
// This file defines the `DiagnosticInfo` objects that `slang-diagnostic-infos.h`
// declares.
//
// This file includes `slang-diagnostic-infos.h` and the definitions that the
// build generates for this file. Like `slang-diagnostic-infos.h`, this file
// must not include any other header of `source/slang`, so that a binary can
// hold these objects without the rest of `source/slang`. The build checks
// that rule in part for `slang-diagnostic-infos.h`, through a unit test that
// includes that header, and it does not check the rule for this file.
//

namespace Slang
{
namespace Diagnostics
{

// The following template generates the definition of each `DiagnosticInfo`
// object.
// The compiler finds a diagnostic by its name through these objects, for
// options such as `-Wno-xxx`. `DiagnosticsLookup::findDiagnosticByName`
// converts the name that it is given to lowerCamelCase and then looks for an
// exact match, so the `name` field of each object has to hold the name of the
// diagnostic in lowerCamelCase.
#if 0 // FIDDLE TEMPLATE:
% local lua_module = require("source/slang/slang-rich-diagnostics.h.lua")
% for _, diagnostic in ipairs(lua_module.getDiagnostics()) do
%     -- The five values below are the values of the fields of `DiagnosticInfo`,
%     -- in the order in which `DiagnosticInfo` declares the fields.
%     local id = diagnostic.code
%     local severity = lua_module.getSeverityEnum(diagnostic.severity)
%     local name = lua_module.toLowerCamelCase(diagnostic.name)
%     -- We escape each backslash and each double quote in the message,
%     -- because the template writes the message into a C++ string literal.
%     -- We write each `$` of the message as `$$`, because `DiagnosticSink`
%     -- reads a `$` in a message format as the start of a directive, and
%     -- reads `$$` as a `$`.
%     local message_format = diagnostic.message:gsub('\\', '\\\\'):gsub('"', '\\"'):gsub('%$', '$$')
%     local level = lua_module.getWarningLevelEnum(diagnostic.level)
const DiagnosticInfo $(lua_module.getInfoObjectName(diagnostic.name)) = {$(id), $(severity), "$(name)", "$(message_format)", $(level)};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-diagnostic-infos.cpp.fiddle"
#endif // FIDDLE END

} // namespace Diagnostics
} // namespace Slang
