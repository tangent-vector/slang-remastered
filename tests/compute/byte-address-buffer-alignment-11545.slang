// byte-address-buffer-alignment-11545.slang

// Diagnostic test for https://github.com/shader-slang/slang/issues/11545
//
// The `alignment` argument of `(RW)ByteAddressBuffer.LoadAligned`/`Store` is a compile-time
// contract: it must be a power of two, and at least the alignment of
// `T`'s scalar components, and a compile-time-constant `location` must be a multiple of it.
// Each violation is reported as a distinct diagnostic.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv -entry computeMain -stage compute

param buffer : RWByteAddressBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // A non-power-of-two alignment is rejected.
    // CHECK-DAG: error[E41301]
    var b : float4 = buffer.LoadAligned<float4>(0, 12);

    // A compile-time-constant location that is not a multiple of the alignment is a
    // self-contradictory call.
    // CHECK-DAG: error[E41303]
    var c : float4 = buffer.LoadAligned<float4>(20, 16);

    // An alignment smaller than the scalar component (a `float` requires 4 bytes, 2 was given).
    // CHECK-DAG: error[E41300]
    var d : float4 = buffer.LoadAligned<float4>(0, 2);

    // The scalar-component check also applies to already-legal scalar accesses that do not need
    // legalization (a `float` load/store): an alignment of 2 is still below the 4-byte requirement.
    // CHECK-DAG: error[E41300]
    var e : float = buffer.LoadAligned<float>(0, 2);
    // CHECK-DAG: error[E41300]
    buffer.Store<float>(0, e, 2);

    buffer.Store<float4>(0, b + c + d);
}
