//TEST:SIMPLE(filecheck=CHECK): -stage compute -target spirv -entry main

param output : RWStructuredBuffer<float>;

// Check that 64bit integer index can be used in structured buffers without conversion to int.

// CHECK: %[[INDEX:[A-Za-z0-9_]+]] = OpLoad %long %{{.*}}
// CHECK: OpAccessChain %_ptr_StorageBuffer_float %output %int_0 %[[INDEX]]

param index : int64_t;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    output[index] = 1;
}
