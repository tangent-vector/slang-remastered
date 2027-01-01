//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT: set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : RWStructuredBuffer<float>;

struct Tx
{
    var x : float;
    subscript<I>(index : I) -> float
        where I:IInteger
    {
        get { return x + index.toInt(); }
        set { x = newValue;}
    }
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var obj : Tx;
    obj[0] = 3.0;
    // CHECK: 5.0
    output[0] = obj[2];
}