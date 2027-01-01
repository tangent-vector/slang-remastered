//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute

// The test check that if an array is used in workgroup, we don't decorate it with array stride decoration.

// The reason we have to check the SPIRV instead of using spirv-val is because slang uses spv1.6 as the target_env,
// but the issue only occurs when the target_env is vulkan1.2+

// CHECK: OpEntryPoint
// CHECK-NOT: OpDecorate %_arr_int_int_2 ArrayStride
struct S
{
    var a : int[2];
}

param input : ParameterBlock<S>;

param output : RWStructuredBuffer<int>;

@Group var s : S;


[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    if (id.x == 0)
    {
        for (var i : int = 0; i < 2; ++i)
        {
            s.a[i] = input.a[i];
        }
    }
    GroupMemoryBarrier();
    output[id.x] = s.a[id.x];
}
