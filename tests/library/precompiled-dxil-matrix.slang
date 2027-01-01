// precompiled-dxil-matrix.slang

// This test imports a precompiled module that exports a matrix type, which is known to
// cause https://github.com/shader-slang/slang/issues/4880 without driver mitigation.

//TEST:COMPILE(id=compile): tests/library/module-library-matrix.slang -o tests/library/module-library-matrix.slang-module -target spirv -embed-downstream-ir -profile lib_6_6 -incomplete-library
//TEST:COMPILE(wait=compile): tests/library/precompiled-dxil-matrix.slang -stage anyhit -entry shadow -target spirv -o precompiled-dxil-matrix.dxil

import "module-library-matrix";

struct ShadowHitInfo
{
    var isHit : bool;
    var seed : uint;
}

struct Attributes
{
    var bary : float2;
}

[shader("anyhit")]
entry_point shadow(payload : inout ShadowHitInfo, attrib : Attributes)
{
    IgnoreHit();
}
