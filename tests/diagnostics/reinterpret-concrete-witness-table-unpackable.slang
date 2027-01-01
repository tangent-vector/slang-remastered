// Verify that the unresolved-generic scan in lowerReinterpret does not walk
// into concrete witness-table entries and mistake their generic-side operands
// for unresolved use-site types. A concrete specialization with an unpackable
// String payload must still report the user-facing AnyValue diagnostic.

//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

interface IHasValue
{
    func get() -> int;
}

struct GenericImpl<T> : IHasValue
{
    var payload : T;
    func get() -> int { return 0; }
}

param outBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var value : GenericImpl<String>;
    value.payload = "hello";
    outBuffer[0] = reinterpret<int>(value);
//CHECK:                           ^ type cannot be packed for dynamic dispatch
//CHECK:                           ^ type 'GenericImpl' contains fields that cannot be packed into ordinary bytes for dynamic dispatch.
}
