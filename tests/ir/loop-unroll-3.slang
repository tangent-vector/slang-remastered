//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:set buffer = ubuffer(data=[0 0 0 0], stride=4)
param buffer : RWStructuredBuffer<float>;

struct Foo<let D : int>
{
    func load() -> float
    {
        var idx : int[D];
        [ForceUnroll]
        for (var i : int = 0; i < D; ++i)
            idx[i] = 0;
        [ForceUnroll]
        for (var i : int = 0; i < D-2; ++i)
            idx[i] = 0;
        var result : float = 100.0;
        [ForceUnroll]
        for (var i : int = 0; i < 1; i++)
            result += buffer[idx[0]];

        return result;
    }
}

//TEST_INPUT:set result = out ubuffer(data=[0 0 0 0], stride=4)
param result : RWStructuredBuffer<float>;

[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var biases : Foo<2> = Foo<2>();

    // Test that we can unroll loops of 0 iterations.
    result[0] = biases.load();

    // CHECK: 100.0
}