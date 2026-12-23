// slang-remastered-hir-nodes.h
#pragma once

///
/// This file declares the node classes of the high-level intermediate representation
/// (HIR) of the remastered front end, and the functions over a node of the HIR.
///
/// The build generates the declarations from the node schema `hir-node-defs.lua`, whose
/// classes are placeholders until the front end has a checker. `node-templates.lua` holds
/// the templates of the declarations, with their documentation.
///

#include "core/slang-signal.h"
#include "slang-remastered-node-classes.h"

namespace SlangRemastered
{

#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/schema/hir-node-defs.lua")
% local nodeTemplates = require("source/slang-remastered/front-end/schema/node-templates.lua")
$(nodeTemplates.getNodeClassesCode(schema))
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/schema/slang-remastered-hir-nodes.h.fiddle"
#endif // FIDDLE END

} // namespace SlangRemastered
