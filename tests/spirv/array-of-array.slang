//TEST:SIMPLE(filecheck=CHECK,no-downstream-validation):-target spirv -entry main -stage compute

param texArray : Texture2D[3][4][5];
param outputBuffer : RWStructuredBuffer<float4>;

// CHECK: OpEntryPoint

[shader("compute")]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = texArray[tid.x][tid.y][tid.z].Load(int3(1,2,3));
}
