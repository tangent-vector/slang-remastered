//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -stage compute -entry computeMain -target spirv

param outputBuffer : RWStructuredBuffer<int>;

func useStruct(s : SomeStruct)
{
    outputBuffer[0] = s.value;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // CHECK: error{{.*}}E39999{{.*}}not enough arguments to call
    var s : SomeStruct = SomeStruct();

    s.value = int(10 + threadId.x);
    useStruct(s);
}

// CHECK: note{{.*}}E40011{{.*}}candidate: SomeStruct.init(int, Texture1D<float>)
struct SomeStruct
{
    var value : int;
    var tex : Texture1D<float>;
}
