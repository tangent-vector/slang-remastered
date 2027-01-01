// `reinterpret` packs its operand into an AnyValue and unpacks the result from it. A type that
// has a size can still hold a value that has no packing, such as an atomic value, and
// `lowerReinterpret` reports such a type in the same way as dynamic dispatch does.

//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

struct Counter
{
    var count : Atomic<int>;
}

struct Bits
{
    var bits : int;
}

param outBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var counter : Counter;
    counter.count.store(3);
    outBuffer[0] = reinterpret<Bits>(counter).bits;
//CHECK:                            ^ type cannot be packed for dynamic dispatch
//CHECK:                            ^ type 'Counter' contains fields that cannot be packed into ordinary bytes for dynamic dispatch.
}
