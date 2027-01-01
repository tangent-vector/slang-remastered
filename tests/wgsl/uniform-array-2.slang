//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct Params{
    var data : int2[2];
    var scalarData : int[2];
}

//TEST_INPUT:set params = cbuffer(data=[0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15])
param params : ConstantBuffer<Params>;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

func helper(v : float2) -> float
{return v.y;}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 17
    outputBuffer[0] = helper(params.data[1]) + params.scalarData[1];
}

