//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<uint64_t>;

func icast(x : double) -> int64_t
{
    return bit_cast<int64_t>(x);
}

func icast(x : uint64_t) -> int64_t
{
    return bit_cast<int64_t>(x);
}

func ucast(x : double) -> uint64_t
{
    return bit_cast<uint64_t>(x);
}

func ucast(x : int64_t) -> uint64_t
{
    return bit_cast<uint64_t>(x);
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain()
{
    var t1 : double = -1.0;
    var t2 : uint64_t = 2;
    gOutputBuffer[0] = uint64_t(icast(t1));    // 0xBFF0000000000000 => 13830554455654793216
    gOutputBuffer[1] = uint64_t(icast(t2));    // 0x0000000000000002 => 2

    var t3 : double = 3.0;
    var t4 : int64_t = -4;
    gOutputBuffer[2] = ucast(t3);   // 0x4008000000000000 => 4613937818241073152
    gOutputBuffer[3] = ucast(t4);   // 0xFFFFFFFFFFFFFFFC => 18446744073709551612
}
