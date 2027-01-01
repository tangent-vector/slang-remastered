//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-render-feature cooperative-vector -output-using-type

// CPU target doesn't support float16_t

// HLSL doesn't support the training operations

// CHECK: type: half
// CHECK-NEXT: 112.000000
// CHECK-NEXT: 2.00
// CHECK-NEXT: 3.00
// CHECK-NEXT: 4.0


//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=2):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<half>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4),name=inputA
param inputA : ByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4),name=output
param output : RWByteAddressBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var vecA : CoopVec<half, 4>;
    for(var i : int = 0; i < vecA.getCount(); ++i)
        vecA[i] = half(i+1);

    output.Store(0, half(111));

    coopVecReduceSumAccumulate(
        vecA,
        output,
        0,
    );

    for(var i : int = 0; i < vecA.getCount(); ++i)
        outputBuffer[i] = output.Load<half>(i * 2);
}

