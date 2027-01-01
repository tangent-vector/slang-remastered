// slang-legacy-front-end-desc.cpp
#include "slang/slang-front-end.h"

//
// This file describes the legacy front end to the compiler's common objects.
//
// The build compiles this file into the legacy front-end objects, and a library holds the
// legacy front end exactly when it links those objects; `source/slang/compiler.md` defines
// the legacy front-end objects and the common objects. A library that holds the legacy
// front end therefore gets the definition of `getFrontEndDesc()` below, and a library that
// holds a different front end has to supply its own.
//

namespace Slang
{

const FrontEndDesc& getFrontEndDesc()
{
    static const FrontEndDesc kLegacyFrontEndDesc = {
        .name = "legacy",
        .canCompileSource = true,
        .readsSourceWhenChecking = false,
        .hasBuiltinModules = true,
    };
    return kLegacyFrontEndDesc;
}

} // namespace Slang
