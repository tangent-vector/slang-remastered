//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func writeSingle<T : __BuiltinFloatingPointType>(offset : inout int, value : T) -> T
{
    outputBuffer[offset++] = __realCast<float>(value);
    return value;
}

func write<each T : __BuiltinFloatingPointType>(tuple : Tuple<T>)
{
    var offset : int = 0;
    expand writeSingle(offset, each tuple);
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 1.0
    // CHECK: 2.0
    // CHECK: 3.0
    // CHECK: 4.0
    let tuple = Tuple<float, half, float, float>(1.0, 2.0h, 3.0, 4.0);
    write(tuple);
}
