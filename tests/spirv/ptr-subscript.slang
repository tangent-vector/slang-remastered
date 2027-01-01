//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage compute

// CHECK: OpEntryPoint

param cbPtr : ConstantBuffer<Ptr<int>>;
[shader("compute")]
entry_point main([SystemValue("DispatchThreadID")] id : int)
{
    // Check that the index operand is translated directly into a 64bit integer
    // in th resulting SPIR-V without any truncations.
    // CHECK: OpPtrAccessChain %_ptr_PhysicalStorageBuffer_int %{{.*}} %long_123
    cbPtr[123ll] = 4;
}
