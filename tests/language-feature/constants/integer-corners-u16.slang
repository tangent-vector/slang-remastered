//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7], stride=2, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint16_t>;

@Compile let u16zero : uint16_t = 0;
@Compile let u16one : uint16_t = 1;
@Compile let u16min : uint16_t = uint16_t(0);      // 0
@Compile let u16max : uint16_t = uint16_t(0xffff); // 65535

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: uint16_t
    outputBuffer[0] = u16max + u16one; // BUF-NEXT: 0
    outputBuffer[1] = u16min - u16one; // BUF-NEXT: 65535
    outputBuffer[2] = u16max * u16max; // BUF-NEXT: 1
    outputBuffer[3] = u16max % u16max; // BUF-NEXT: 0
    outputBuffer[4] = u16one % u16max; // BUF-NEXT: 1
    outputBuffer[5] = u16max % u16one; // BUF-NEXT: 0
    outputBuffer[6] = u16max / u16max; // BUF-NEXT: 1
    outputBuffer[7] = u16one / u16max; // BUF-NEXT: 0
}

