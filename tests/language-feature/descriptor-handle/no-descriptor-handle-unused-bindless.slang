//TEST:SIMPLE(filecheck=IR):-target spirv-asm -stage compute -entry computeMain -dump-ir-after collectMetadata

param gInput : RWStructuredBuffer<float>;
param gOutput : RWStructuredBuffer<float>;

//IR-LABEL: ### AFTER collectMetadata:
//IR-NOT: [nameHint("__slang_resource_heap")]
//IR-NOT: LoadResourceDescriptorFromHeap
//IR-NOT: SPIRVLoadDescriptorFromHeap
//IR-NOT: getElement(%x5Fx5Fslangx5Fresourcex5Fheap

[shader("compute")]
[Shader("compute")]
[NumThreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : uint = uint(dispatchThreadID.x);
    gOutput[tid] = gInput[tid] + 1.0f;
}
