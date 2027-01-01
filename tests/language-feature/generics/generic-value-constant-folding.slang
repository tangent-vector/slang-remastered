//TEST:COMPARE_COMPUTE(targets=all): -output-using-type

struct PlusOne<let v : int>
{
    static @Compile let value : int = v > 0? v + 1 : v - 1;
}

struct GetConst<let v : int, let u : int>
{
    static @Compile let value : int = (u/2+v)*(u+v) / PlusOne<u-1>.value;
    var arr : int[value];
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var arr : int[GetConst<5, 2>.value + 1];
    var obj : GetConst<5, 3>;
    obj.arr[0] = GetConst<5, 3>.value + 1;
    outputBuffer[tid] = obj.arr[0];
}
