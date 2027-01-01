//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[7 7 7 7 7 7 7 7], stride=1, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint8_t>;

@Compile let u8zero : uint8_t = 0;
@Compile let u8one : uint8_t = 1;
@Compile let u8min : uint8_t = uint8_t(0);    // 0
@Compile let u8max : uint8_t = uint8_t(0xff); // 255

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: uint8_t
    outputBuffer[0] = u8max + u8one; // BUF-NEXT: 0
    outputBuffer[1] = u8min - u8one; // BUF-NEXT: 255
    outputBuffer[2] = u8max * u8max; // BUF-NEXT: 1
    outputBuffer[3] = u8max % u8max; // BUF-NEXT: 0
    outputBuffer[4] = u8one % u8max; // BUF-NEXT: 1
    outputBuffer[5] = u8max % u8one; // BUF-NEXT: 0
    outputBuffer[6] = u8max / u8max; // BUF-NEXT: 1
    outputBuffer[7] = u8one / u8max; // BUF-NEXT: 0
}

