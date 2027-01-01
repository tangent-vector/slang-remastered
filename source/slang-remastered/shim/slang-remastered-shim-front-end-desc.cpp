// slang-remastered-shim-front-end-desc.cpp
#include "slang/slang-front-end.h"

//
// This file describes the remastered front end to the compiler's common objects.
//
// The description draws on two sources. The name identifies the front end, whichever
// library links it, and the front end supplies it. The shim states the two properties,
// `readsSourceWhenChecking` and `hasBuiltinModules`, which say what the common objects can
// ask of the front end. The values of the properties depend on the shim as well as on the
// front end, because the common objects reach the front end only through the functions
// that the shim defines.
//

#include "slang-remastered/front-end/slang-remastered-front-end.h"

namespace Slang
{

const FrontEndDesc& getFrontEndDesc()
{
    // The remastered front end lexes and parses the source files itself when it checks a
    // translation unit, so it needs neither the preprocessor nor the parser of the legacy
    // front end. The remastered front end has no builtin module. It has a core module of
    // its own, which it checks from text in the compile scope of each module, and which no
    // global session holds.
    //
    static const FrontEndDesc kRemasteredFrontEndDesc = {
        .name = SlangRemastered::getFrontEndName(),
        .readsSourceWhenChecking = true,
        .hasBuiltinModules = false,
    };
    return kRemasteredFrontEndDesc;
}

} // namespace Slang
