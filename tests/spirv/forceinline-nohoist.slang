//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry main

// Verify that the call to dot is after the conditional branch.

// CHECK: OpBranchConditional
// CHECK: OpDot

[ForceInline]
func test(x : bool, a : float3, b : float3) -> float {
    var result : float = 0;
    if(x) {
        result = dot(a, b);
    }
    return result;
}

func caller(@Uniform x : bool, @Uniform a : float3, @Uniform b : float3) -> float {
    return test(x, a, b);
}

param output : RWStructuredBuffer<float>;

param branchCheck : bool;
param uniformA : float3;
param uniformB : float3;

[numthreads(1,1,1)]
[shader("compute")]
entry_point main()
{
    output[0] = caller(branchCheck, uniformA, uniformB);
}
