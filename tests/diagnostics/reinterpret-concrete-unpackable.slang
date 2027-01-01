// Verify that `lowerReinterpret` still diagnoses concrete string types
// that cannot be packed into AnyValue. The unresolved-generic skip in that
// pass must not hide user-facing errors for live concrete reinterprets.

//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

param outBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var value : String = "hello";
    outBuffer[0] = reinterpret<int>(value);
//CHECK:                           ^ type cannot be packed for dynamic dispatch
//CHECK:                           ^ type 'string' contains fields that cannot be packed into ordinary bytes for dynamic dispatch.
}
