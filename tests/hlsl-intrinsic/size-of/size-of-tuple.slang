//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

struct Thing<each T>
{
    var val : int;
    var tuple : Tuple<expand each T>;
}

func tupleSize1<T>(vals : T) -> int
{
    return sizeof(Tuple<T>);
}

func tupleSize2<each T>(vals : T) -> int
{
    return sizeof(Tuple<expand each T>);
}

func tupleSize3<each T>(vals : T) -> int
{
    return sizeof(Tuple<int, expand each T>);
}

func tupleSize4<each T>(vals : T) -> int
{
    return sizeof(Thing<expand each T>);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = tupleSize2(); // CHECK: 0
    outputBuffer[1] = tupleSize3(); // CHECK-NEXT: 4
    outputBuffer[2] = tupleSize4(); // CHECK-NEXT: 4

    outputBuffer[3] = tupleSize1(1); // CHECK-NEXT: 4
    outputBuffer[4] = tupleSize2(1,2); // CHECK-NEXT: 8
    outputBuffer[5] = tupleSize3(1,2,3); // CHECK-NEXT: 10
    outputBuffer[6] = tupleSize4(1,2,3,4); // CHECK-NEXT: 14
}
