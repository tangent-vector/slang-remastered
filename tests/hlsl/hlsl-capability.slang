// TODO: Remove `no-downstream-validation` when DXC accepts the output. `-capability hlsl_2018` makes `slangc` emit `&&` and `||` on vectors, and DXC rejects this for HLSL 2021 (the default).
//TEST:SIMPLE(filecheck=CHECK_CS_CAP,no-downstream-validation): -target spirv -stage compute -entry computeMain -profile cs_6_3 -capability hlsl_2018
// TODO: Remove `no-downstream-validation` when DXC accepts the output. `-capability hlsl_2018` makes `slangc` emit `&&` and `||` on vectors, and DXC rejects this for HLSL 2021 (the default).
//TEST:SIMPLE(filecheck=CHECK_SM_CAP,no-downstream-validation): -target spirv -stage compute -entry computeMain -profile sm_6_3 -capability hlsl_2018

// Test IR code generation for the `?:` "select" operator with the hlsl_2018 capability and cs_6_3 profile.

// Verify that select is emitted for cs_6_3 and sm_6_3.
// CHECK_CS: select({{.*}})
// CHECK_SM: select({{.*}})
// CHECK_CS-NOT: {{.*}}?{{.*}}:{{.*}}
// CHECK_SM-NOT: {{.*}}?{{.*}}:{{.*}}

// Verify that select is not emitted for cs_6_3 and sm_6_3 with the hlsl_2018 capability.
// CHECK_CS_CAP-NOT: select({{.*}})
// CHECK_SM_CAP-NOT: select({{.*}})
// CHECK_CS_CAP: {{.*}}?{{.*}}:{{.*}}
// CHECK_SM_CAP: {{.*}}?{{.*}}:{{.*}}

param outputBuffer : RWStructuredBuffer<int>;
@Strand var result : int = 0;
func assignFunc(index : int) -> bool2
{
    result++;
    return bool2(true);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var index : int = dispatchThreadID.x;

    if (all(bool2(index >= 1) && assignFunc(index)))
    {
        result++;
    }

    if (all(bool2(index >= 2) || !assignFunc(index)))
    {
        result++;
    }

    if (all(bool2(index >= 3) ? assignFunc(index) : bool2(false)))
    {
        result++;
    }

    outputBuffer[index] = result;
}
