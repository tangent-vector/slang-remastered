//TEST:SIMPLE(diag=CHECK, non-exhaustive): -target spirv -stage compute -entry computeMain
//TEST:SIMPLE(diag=CHECK, non-exhaustive): -target spirv -stage vertex -entry vertexMain

// SubpassInput requires the fragment stage; using it in compute or vertex should fail.

// CHECK: error[E36107]
// CHECK: SubpassLoad

param outputBuffer : RWStructuredBuffer<float4>;
[vk.input_attachment_index(0)] param input0 : SubpassInput<float4>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = input0.SubpassLoad();
}

[shader("vertex")]
entry_point vertexMain([SystemValue("Position")] result : out float4)
{
    { result = input0.SubpassLoad(); return; }
}
