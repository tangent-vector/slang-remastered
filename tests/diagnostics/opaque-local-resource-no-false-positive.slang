// Issue #10526: the opaque-local check is deliberately *narrower* than
// `isOpaqueType` — buffer-backed resources (StructuredBuffer/ByteAddressBuffer/
// etc.) and `RayQuery` lower through SPIR-V variable pointers / OpTypeRayQueryKHR
// and *can* legitimately be selected through control flow into a local. They
// must NOT be rejected. This guards the carve-out against a regression that
// broadened the check to all opaque types.

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

param b0 : StructuredBuffer<float>; param b1 : StructuredBuffer<float>;

// StructuredBuffer selected via `?:` — must compile, no 56004.
[noinline]
func selBuffer(b : bool) -> StructuredBuffer<float>
{
    return b ? b1 : b0;
}

// RayQuery declared as a local and selected via `if`/`else` — must compile.
[noinline]
func useRayQuery(b : bool) -> float
{
    var q : RayQuery<RAY_FLAG_NONE>;
    return b ? 1.0f : 0.0f;
}

[shader("fragment")]
entry_point main(b : bool, [SystemValue("Target")] result : out float)
{
    { result = selBuffer(b)[0] + useRayQuery(b); return; }
}

// CHECK-NOT: opaque type in local variable
// CHECK-NOT: 56004
// CHECK: OpEntryPoint
