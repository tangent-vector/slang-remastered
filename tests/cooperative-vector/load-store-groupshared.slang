//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-render-feature cooperative-vector

//DXIL: result code = 0

// CHECK: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 3
// CHECK-NEXT: 4
// CHECK-NEXT: 5

//TEST_INPUT:ubuffer(data=[1 2 3 4 5]):name=input
param input : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0]):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint32_t>;

@Group var temp : uint32_t[5];

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let vec = coopVecLoad<5, uint32_t>(input);
    vec.store(temp);
    let result = coopVecLoadGroupshared<5>(temp);
    for(var i : int = 0; i < result.getCount(); ++i)
        outputBuffer[i] = result[i];
}
