//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[7 7 7 7 7 7 7 7], stride=4, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint32_t>;

@Compile let u32zero : uint32_t = 0;
@Compile let u32one : uint32_t = 1;
@Compile let u32min : uint32_t = uint32_t(0);          // 0
@Compile let u32max : uint32_t = uint32_t(0xffffffff); // 4294967295

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: uint32_t
    outputBuffer[0] = u32max + u32one; // BUF-NEXT: 0
    outputBuffer[1] = u32min - u32one; // BUF-NEXT: 4294967295
    outputBuffer[2] = u32max * u32max; // BUF-NEXT: 1
    outputBuffer[3] = u32max % u32max; // BUF-NEXT: 0
    outputBuffer[4] = u32one % u32max; // BUF-NEXT: 1
    outputBuffer[5] = u32max % u32one; // BUF-NEXT: 0
    outputBuffer[6] = u32max / u32max; // BUF-NEXT: 1
    outputBuffer[7] = u32one / u32max; // BUF-NEXT: 0
}


