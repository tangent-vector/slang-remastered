//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

@Compile let X : uint64_t = 0xFFFFFFFFFFFFFFFFull;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var x : uint64_t = 0xFFFFFFFFFFFFFFFFull;
    var arr : int[(X > 5ull) ? 1 : 2];
    outputBuffer[0] = arr.getCount();                         // front-end fold
}
// CHECK: type: int32_t
// CHECK-NEXT: 1
