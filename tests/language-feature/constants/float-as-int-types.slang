//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4, count=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Test __floatAsInt with half, float, and double types
// Each returns the appropriate integer type based on input

// Half (16-bit float) -> int16_t
// half 1.0 = 0x3C00 = 15360
@Compile let halfOne : int16_t = __floatAsInt(1.0h);

// Float (32-bit) -> int32_t
// float 1.0 = 0x3F800000 = 1065353216
@Compile let floatOne : int = __floatAsInt(1.0f);

// Double (64-bit) -> int64_t
// double 1.0 = 0x3FF0000000000000 = 4607182418800017408
@Compile let doubleOne : int64_t = __floatAsInt(1.0lf);

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Half 1.0h bit pattern: 0x3C00 = 15360
    // BUF: 15360
    outputBuffer[0] = int(halfOne);

    // Float 1.0f bit pattern: 0x3F800000 = 1065353216
    // BUF-NEXT: 1065353216
    outputBuffer[1] = floatOne;

    // Double 1.0lf lower 32 bits: 0x00000000 = 0
    // BUF-NEXT: 0
    outputBuffer[2] = int(doubleOne & 0xFFFFFFFF);

    // Double 1.0lf upper 32 bits: 0x3FF00000 = 1072693248
    // BUF-NEXT: 1072693248
    outputBuffer[3] = int(doubleOne >> 32);
}
