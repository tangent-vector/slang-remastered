//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain -output-using-type

// Test that we always emit correct type for system value and insert conversion logic
// if the declared type of the SV is different from the spec-defined type.

//TEST_INPUT: ubuffer(data=[0], stride=1):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT: ubuffer(data=[5 0 0 0 0 0 0 0], stride=4, count=32):name buffer
param buffer : RWByteAddressBuffer;

struct TestStruct
{
    var a : uint8_t;
    var b : float;
}

// METAL: void computeMain(uint3 tid{{.*}}
// METAL: uint(int(tid{{.*}}.x))

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int)
{
    buffer.Store(16, buffer.Load<TestStruct>(tid));
    // BUF: 5
    outputBuffer[0] = buffer.Load<TestStruct>(16).a;
}
