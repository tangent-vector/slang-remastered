//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<int>;

interface Base
{
    func getValue() -> int;
    func getValue(a : float) -> int;
}

struct Impl1 : Base
{
    // This is static and allowed to implement interface's non-static method.
    static func getValue() -> int { return 5; }
    func getValue(a : float) -> int { return int(a) + 5; }
}

struct Impl2 : Base
{
    // This is static with one default parameter and allowed to implement interface's non-static method.
    static func getValue(a : int = 3) -> int { return a + 5; }
    func getValue(a : float) -> int { return int(a) + 5; }
}

func callGet<T : Base>(t : T) -> int
{
    return t.getValue();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var impl1 : Impl1;
    var impl2 : Impl2;

    var index : uint = 0;

    outputBuffer[index++] = Impl1.getValue();
    outputBuffer[index++] = callGet(impl1);

    outputBuffer[index++] = Impl2.getValue();
    outputBuffer[index++] = callGet(impl2);
    outputBuffer[index++] = impl2.getValue(5);
}
