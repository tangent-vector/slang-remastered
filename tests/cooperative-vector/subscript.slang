//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-render-feature cooperative-vector -output-using-type

//DXIL: result code = 0

// CHECK: type: int32_t
// CHECK-NEXT: 2
// CHECK-NEXT: 4
// CHECK-NEXT: 6
// CHECK-NEXT: 8

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int32_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var vec : CoopVec<int32_t, 4>;
    vec[0] = 2;
    vec[1] = vec[0]+2;
    vec[2] = vec[1]+2;
    vec[3] = vec[2]+2;

    for(var i : int = 0; i < vec.getCount(); ++i)
        outputBuffer[i] = vec[i];
}
