// byte-address-buffer.slang

//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 1 2 3]):name=inputBuffer
param inputBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0]):out,name=outputBuffer
param outputBuffer : RWByteAddressBuffer;

func testInt64(val : uint)
{
    // Load a 32-bit value from the input buffer
    var tmp : uint = inputBuffer.Load(uint(val * 4));

    // Cast to uint64_t
    var tmp64 : uint64_t = uint64_t(tmp) + 1;

    // Store the result back as uint64_t
    outputBuffer.Store(uint(val * 8), tmp64);
}

[numthreads(4, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    testInt64(tid);
}
