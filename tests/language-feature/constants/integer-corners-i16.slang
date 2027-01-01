//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[0xAAAAAAAA 0xAAAAAAAA], stride=2, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int16_t>;

@Compile let i16zero : int16_t = 0;
@Compile let i16one : int16_t = 1;
@Compile let i16min : int16_t = int16_t(-0x8000); // -32768
@Compile let i16max : int16_t = int16_t(0x7fff);  // 32767

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: int16_t
    outputBuffer[0] = i16max + i16one; // BUF-NEXT: -32768
    outputBuffer[1] = i16min - i16one; // BUF-NEXT: 32767
    outputBuffer[2] = i16max * i16max; // BUF-NEXT: 1
    outputBuffer[3] = i16max % i16max; // BUF-NEXT: 0
    outputBuffer[4] = i16one % i16max; // BUF-NEXT: 1
    outputBuffer[5] = i16max % i16one; // BUF-NEXT: 0
    outputBuffer[6] = i16max / i16max; // BUF-NEXT: 1
    outputBuffer[7] = i16one / i16max; // BUF-NEXT: 0
}

