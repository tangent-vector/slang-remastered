//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

interface ITestB
{
    static func eval<let N : uint>(val : uint[N], res : out uint[N]);
}

struct TestB : ITestB
{
    static func eval<let N : uint>(val : uint[N], res : out uint[N])
    {
        static @Compile let scale : uint = 3 * N;
        for (var i : uint = 0; i < N; i++)
            res[i] = scale * val[i];
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    let i : uint = threadID.x;

    var val : uint[4] = uint[4](i, i + 1, i + 2, i + 3);
    var res : uint[4];

    var test : TestB;
    test.eval<4>(val, res);

    // CHECK: 0
    outputBuffer[0] = res[0];
    // CHECK: 12
    outputBuffer[1] = res[1];
    // CHECK: 24
    outputBuffer[2] = res[2];
    // CHECK: 36
    outputBuffer[3] = res[3];
}