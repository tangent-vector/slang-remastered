//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[7 7 7 7 7 7 7 7], stride=8, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint64_t>;

@Compile let u64zero : uint64_t = 0;
@Compile let u64one : uint64_t = 1;
@Compile let u64min : uint64_t = uint64_t(0);                    // 0
@Compile let u64max : uint64_t = uint64_t(0xffffffffffffffffULL); // 18446744073709551615

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: uint64_t
    outputBuffer[0] = u64max + u64one; // BUF-NEXT: 0
    outputBuffer[1] = u64min - u64one; // BUF-NEXT: 18446744073709551615
    outputBuffer[2] = u64max * u64max; // BUF-NEXT: 1
    outputBuffer[3] = u64max % u64max; // BUF-NEXT: 0
    outputBuffer[4] = u64one % u64max; // BUF-NEXT: 1
    outputBuffer[5] = u64max % u64one; // BUF-NEXT: 0
    outputBuffer[6] = u64max / u64max; // BUF-NEXT: 1
    outputBuffer[7] = u64one / u64max; // BUF-NEXT: 0
}


