//TEST:SIMPLE(filecheck=CHECK): -target spirv
//CHECK: OpEntryPoint

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    outputBuffer[0] = 42;
}
