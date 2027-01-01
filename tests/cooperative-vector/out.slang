//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-render-feature cooperative-vector -output-using-type

// CHECK: type: float
// CHECK-NEXT: 2.000000
// CHECK-NEXT: 4.000000
// CHECK-NEXT: 6.000000
// CHECK-NEXT: 8.000000

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func doubleCoopVec(vec : CoopVec<float, 4>, result : out CoopVec<float, 4>)
{
    result = vec * 2.0;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let vec = CoopVec<float, 4>(1.0, 2.0, 3.0, 4.0);
    var result : CoopVec<float, 4>;
    doubleCoopVec(vec, result);
    result.store(outputBuffer, 0);
}
