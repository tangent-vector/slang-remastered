//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[7 7 7 7 7 7 7 7], stride=1, count=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int8_t>;

@Compile let i8zero : int8_t = 0;
@Compile let i8one : int8_t = 1;
@Compile let i8min : int8_t = int8_t(-0x80); // -128
@Compile let i8max : int8_t = int8_t(0x7f);  // 127

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // BUF: type: int8_t
    outputBuffer[0] = i8max + i8one; // BUF-NEXT: -128
    outputBuffer[1] = i8min - i8one; // BUF-NEXT: 127
    outputBuffer[2] = i8max * i8max; // BUF-NEXT: 1
    outputBuffer[3] = i8max % i8max; // BUF-NEXT: 0
    outputBuffer[4] = i8one % i8max; // BUF-NEXT: 1
    outputBuffer[5] = i8max % i8one; // BUF-NEXT: 0
    outputBuffer[6] = i8max / i8max; // BUF-NEXT: 1
    outputBuffer[7] = i8one / i8max; // BUF-NEXT: 0
}

