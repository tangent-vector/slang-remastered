// precompiled-spirv-pointer-param.slang

// A test that uses slang-modules with embedded precompiled SPIRV and a library containing
// a function with a pointer parameter.
// The test compiles a library slang (module-library-pointer-param.slang) with -embed-downstream-ir then links the
// library to entrypoint slang (this file).
// The test passes if there is no errror thrown.
// TODO: Check if final linkage used only the precompiled spirv.

//TEST:COMPILE(id=compile): tests/library/module-library-pointer-param.slang -o tests/library/module-library-pointer-param.slang-module -target spirv -embed-downstream-ir -incomplete-library
//TEST:COMPILE(wait=compile,no-downstream-validation): tests/library/precompiled-spirv-pointer-param.slang -target spirv -stage anyhit -entry anyhit -o tests/library/linked.spirv

import "module-library-pointer-param";

struct Payload
{
    var val : int;
}

struct Attributes
{
    var bary : float2;
}

[vk.push_constant] param g_int : int*;

[shader("anyhit")]
entry_point anyhit(payload : inout Payload, attrib : Attributes)
{
    payload.val = ptrFunc(g_int);
}
