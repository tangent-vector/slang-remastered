//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

struct Thing<T>
{
    var data : uint8_t[sizeof(T)];
}

struct AlignThing<T>
{
    var data : uint8_t[alignof(T)];
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = asint(dispatchThreadID.x);

    var size : int = 0;

    switch (idx)
    {
        case 0: size = sizeof(Thing<float>); break;
        case 1: size = sizeof(Thing<float3>); break;
        case 2: size = sizeof(AlignThing<float>); break;
        case 3: size = sizeof(AlignThing<float3>); break;
    }

    // CHECK: 4
    // CHECK-NEXT: C
    // CHECK: 4
    // CHECK-NEXT: 4
    outputBuffer[idx] = size;
}
