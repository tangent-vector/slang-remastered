//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry computeMain

//CHECK: %[[NULLPTR_VAL:[a-zA-Z0-9_]+]] = OpConvertUToPtr %_ptr_PhysicalStorageBuffer_int %{{.*}}
//CHECK: OpStore %ptr %[[NULLPTR_VAL]]

[vk.push_constant] param dest : int*;
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var ptr : int* = nullptr;
    if (dispatchThreadID.x % 2 == 0) ptr = dest;
    if (ptr) *ptr = 123;

}
