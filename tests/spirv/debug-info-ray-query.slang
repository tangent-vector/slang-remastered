//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -g2

// RayQuery is an opaque builtin. This test uses two [noinline] function parameters as a simple
// fixture that forces each distinct instantiation to be retained and emitted into debug info.
// Its ray-flags operand must appear in the name, so the two instantiations below — which differ only
// in flags — are distinguished instead of both rendering the literal "unnamed" that a missing
// getTypeNameHint case would produce.

param outBuf : RWStructuredBuffer<float>;

[noinline]
func useRayQueryNone(q : RayQuery<RAY_FLAG_NONE>, r : float) -> float
{
    return r;
}
[noinline]
func useRayQueryForceOpaque(q : RayQuery<RAY_FLAG_FORCE_OPAQUE>, r : float) -> float
{
    return r;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var q0 : RayQuery<RAY_FLAG_NONE>;
    var q1 : RayQuery<RAY_FLAG_FORCE_OPAQUE>;
    outBuf[tid.x] = useRayQueryNone(q0, 1.0) + useRayQueryForceOpaque(q1, 1.0);
}

// CHECK-DAG: %[[DEBUG_INFO_NONE:[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugInfoNone

// CHECK-DAG: %[[RQ0_NAME:[0-9]+]] = OpString "RayQuery<0>"
// CHECK-DAG: %[[RQ0_LINKAGE:[0-9]+]] = OpString "@RayQuery<0>"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[RQ0_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[RQ0_LINKAGE]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}
// CHECK-DAG: %[[RQ1_NAME:[0-9]+]] = OpString "RayQuery<1>"
// CHECK-DAG: %[[RQ1_LINKAGE:[0-9]+]] = OpString "@RayQuery<1>"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[RQ1_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[RQ1_LINKAGE]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}
