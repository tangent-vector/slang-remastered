// slang-remastered-shim-front-end-desc.cpp
#include "slang/slang-front-end.h"

//
// This file describes the remastered front end to the compiler's common objects.
//
// The description draws on two sources. The name identifies the front end, whichever
// library links it, and the front end supplies it. The shim states the two properties,
// `canCompileSource` and `hasBuiltinModules`, which say what the common objects can ask of
// the front end. The values of the two properties depend on the shim as well as on the
// front end, because the common objects reach the front end only through the functions that
// the shim defines.
//

#include "slang-remastered/front-end/slang-remastered-front-end.h"

namespace Slang
{

const FrontEndDesc& getFrontEndDesc()
{
    // Both properties are false. The shim defines no function through which the common
    // objects could have the remastered front end compile source code, and no builtin
    // modules have been written for the remastered front end.
    //
    static const FrontEndDesc kRemasteredFrontEndDesc = {
        .name = SlangRemastered::getFrontEndName(),
        .canCompileSource = false,
        .hasBuiltinModules = false,
    };
    return kRemasteredFrontEndDesc;
}

} // namespace Slang
