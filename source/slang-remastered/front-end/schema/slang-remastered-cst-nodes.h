// slang-remastered-cst-nodes.h
#pragma once

///
/// This file declares the node classes of the concrete syntax tree (CST) of the
/// remastered front end, and the functions over a node of the CST.
///
/// The build generates the declarations from the node schema `cst-node-defs.lua`, whose
/// classes are placeholders until the front end has a parser. `node-templates.lua` holds
/// the templates of the declarations, with their documentation.
///

#include "core/slang-signal.h"
#include "slang-remastered-node-classes.h"

namespace SlangRemastered
{

#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/schema/cst-node-defs.lua")
% local nodeTemplates = require("source/slang-remastered/front-end/schema/node-templates.lua")
$(nodeTemplates.getNodeClassesCode(schema))
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/schema/slang-remastered-cst-nodes.h.fiddle"
#endif // FIDDLE END

} // namespace SlangRemastered
