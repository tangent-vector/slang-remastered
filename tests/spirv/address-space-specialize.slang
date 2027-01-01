//TEST:SIMPLE(filecheck=CHECK_EXPERIMENTAL):-target spirv -entry main -stage compute -enable-experimental-passes
//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute

// Test that we can pass arguments in different address space to an `inout` parameter, and have
// the callee specialized to the address space of the argument.
// If successful, we should generate SPIRV that passes validation.

@Strand var gArray0 : int[2];
@Group var gArray1 : int[2];

// Note: static globals are inside a context variable
// CHECK_EXPERIMENTAL: OpTypeArray %int %int_2
// CHECK_EXPERIMENTAL: OpVariable %_ptr_Function__arr_int_int_2 Function
// CHECK_EXPERIMENTAL: %array_0 = OpFunctionParameter %_ptr_Workgroup__arr_int_int_2


// CHECK: %array = OpFunctionParameter %_ptr_Private__arr_int_int_2
// CHECK: %array_0 = OpFunctionParameter %_ptr_Workgroup__arr_int_int_2

[noinline]
func modify(array : inout int[2])
{
    array[0] = 1;
    array[1] = 2;
}

[noinline]
func atomicOp(array : inout int[2])
{
    InterlockedAdd(array[0], 1);
}

param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    modify(gArray0);
    modify(gArray1);
    atomicOp(gArray1);
    output[0] = gArray0[0] + gArray1[1];
}
