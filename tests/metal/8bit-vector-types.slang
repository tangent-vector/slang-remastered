//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4, counter=1):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func createUChar2() -> uint8_t2
{
    return uint8_t2(1, 2);
}

func createChar2() -> int8_t2
{
    return int8_t2(3, 4);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // MTL: uchar2
    // MTL: char2
    var u8v2 : uint8_t2 = createUChar2();
    var i8v2 : int8_t2 = createChar2();

    // BUF: {{^}}4{{$}}
    outputBuffer[0] = u8v2.x + i8v2.x;
}
