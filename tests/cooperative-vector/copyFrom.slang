//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-render-feature cooperative-vector -output-using-type

//DXIL: result code = 0

// CHECK: type: int32_t
// CHECK-NEXT: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 3
// CHECK-NEXT: 4

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int32_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let v = CoopVec<float, 4>(1,2,3,4);
    var result : CoopVec<int32_t, 4>;
    result.copyFrom(v);
    for(var i : int = 0; i < result.getCount(); ++i)
        outputBuffer[i] = result[i];
}
