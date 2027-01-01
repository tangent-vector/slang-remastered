//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -experimental-feature -I tests/numerics -o exported-import.hlsl

import exported_import_lib;

param outputBuffer : RWStructuredBuffer<float3>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var result : float3 = exportedWave(float3(1.0));
    outputBuffer[0] = result;
}
