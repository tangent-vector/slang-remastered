//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct MyPoint { var x : int; var y : int; var type : int; }

struct Params{
    var data : MyPoint[2];
}

//TEST_INPUT:set params = cbuffer(data=[0 1 2 3 4 5 6 7 8 9 10 11])
param params : ConstantBuffer<Params>;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 5
    outputBuffer[0] = float(params.data[1].y);
}

