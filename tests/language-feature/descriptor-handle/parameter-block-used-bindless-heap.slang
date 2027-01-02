//TEST:SIMPLE(filecheck=IR):-target spirv-asm -stage compute -entry computeMain -dump-ir-after collectMetadata

param gInput : RWStructuredBuffer<float>;
param gOutput : RWStructuredBuffer<float>;

//IR-LABEL: ### AFTER collectMetadata:
//IR-NOT: LoadResourceDescriptorFromHeap
//IR-NOT: SPIRVLoadDescriptorFromHeap
//IR: [nameHint("__slang_resource_heap")]
//IR: = global_param
//IR-NOT: LoadResourceDescriptorFromHeap
//IR-NOT: SPIRVLoadDescriptorFromHeap
//IR: getElement(%x5Fx5Fslangx5Fresourcex5Fheap
//IR-NOT: LoadResourceDescriptorFromHeap
//IR-NOT: SPIRVLoadDescriptorFromHeap

struct P
{
        var t : Texture2D.Handle;
}

param p1 : ParameterBlock<P>;

[shader("compute")]
[Shader("compute")]
[NumThreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : uint = uint(dispatchThreadID.x);
    gOutput[tid] = gInput[tid] + p1.t.Load(int3(0,0,0)).x * gOutput[tid];
}
