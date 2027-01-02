// array-size-static-const-2.hlsl
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

interface IA
{
    static @Compile let M : int;
}
struct B : IA
{
    static @Compile let M : int = 2;
}
struct GenType<T : __BuiltinIntegerType, A: IA, let N : int>
{
    static @Compile let HalfN : int = N > 1? N / A.M : 1;
    func sum(arr : T[HalfN]) -> T
    {
        var rs : T = T(0);
        for (var i : int = 0; i < HalfN; i++)
            rs += arr[i];
        return rs;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var arr : int[2] = int[2](1, 2);
    var obj : GenType<int, B, 4>;
    outputBuffer[0] = uint(obj.sum(arr));
}