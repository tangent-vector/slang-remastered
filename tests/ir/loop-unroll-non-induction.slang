//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type -xslang -g0

//TEST_INPUT:set output = out ubuffer(data=[0 0], stride=4)

param output : RWStructuredBuffer<int>;

func calcOffset(rank : uint) -> int
{
    var offset : uint = 1;
    [ForceUnroll]
    for (var i : int = 0; i < 3; i++)
    {
        if (uint(i) >= rank)
            break;
        offset = uint(i*2);
    }
    return int(offset);
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 2
    output[0] = calcOffset(2);
    // CHECK: 1
    output[1] = calcOffset(0);
}
