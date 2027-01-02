//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -entry computeMain -output-using-type

//TEST_INPUT: ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Note, it appears that -2 works fine.
@Compile let u32Const : uint32_t = uint32_t(uint(0xffffffff)); // -1 or max
@Compile let i32Const : int32_t = 1;
@Compile let u64Const : uint64_t = 0xffffffffffffffffULL; // -1 or max
@Compile let i64Const : int64_t = 1;

func Test_CompileTimeDiv() -> bool
{
    // SOURCE-LABEL: Test_CompileTimeDiv
    // SOURCE-NOT: % {{.*}}-
    return true
        && ((1u / u32Const) == 0u)
        && ((1 / u32Const) == 0)
        && ((uint32_t(1) / u32Const) == uint32_t(0))
        && ((uint32_t(int32_t(1)) / u32Const) == uint32_t(0))
        && ((uint32_t(i32Const) / u32Const) == uint32_t(0))
        && ((uint32_t(1) / u64Const) == uint64_t(0))
        && ((uint64_t(int32_t(1)) / u64Const) == uint64_t(0))
        && ((uint64_t(i32Const) / u64Const) == uint64_t(0))
        && ((uint64_t(1) / u64Const) == uint64_t(0))
        && ((uint64_t(int64_t(1)) / u64Const) == uint64_t(0))
        && ((uint64_t(i64Const) / u64Const) == uint64_t(0))
        ;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // BUF:1
    // SOURCE-LABEL: Test_CompileTimeDiv
    outputBuffer[0] = int(true
        && uint(-1) == u32Const
        && uint64_t(-1) == u64Const
        && Test_CompileTimeDiv());
    // outputBuffer[0] = (int)((i64Const / u64Const) & 0xffffffff)
}
