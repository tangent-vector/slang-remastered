// Manual serialization of interface-typed values into a raw uint buffer using
// bit_cast, then deserialization back to interface type.
//
// Blocked on the same two sub-issues as bit-cast-interface-roundtrip:
//   #10221 — bit_cast extracts concrete payload instead of full existential
//   #10222 — specialization lowers existential to compact tagged-union
// See parent issue #9920.

//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain -conformance "FooA:IFoo=0" -conformance "FooB:IFoo=1"

[anyValueSize(16)]
interface IFoo
{
    func eval() -> float;
}

struct FooA : IFoo
{
    var x : float;
    func eval() -> float { return x; }
}

struct FooB : IFoo
{
    var x : float;
    func eval() -> float { return x * 2.0; }
}

@Compile let kRawUints : int = 8;

struct RawExistential
{
    var data : uint[kRawUints];
}

func serialize(foo : IFoo, buf : RWStructuredBuffer<uint>, baseSlot : int)
{
    var raw : RawExistential = bit_cast<RawExistential>(foo);
    for (var i : int = 0; i < kRawUints; i++)
        buf[baseSlot + i] = raw.data[i];
}

func deserialize(buf : RWStructuredBuffer<uint>, baseSlot : int) -> IFoo
{
    var raw : RawExistential;
    for (var i : int = 0; i < kRawUints; i++)
        raw.data[i] = buf[baseSlot + i];
    return bit_cast<IFoo>(raw);
//CHECK:                 ^ cannot bit-cast to existential (non-concrete) type
}

param outputBuffer : RWStructuredBuffer<float>;
param storageBuf : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var fooA : IFoo = createDynamicObject<IFoo>(id, 3.0);
    serialize(fooA, storageBuf, 0);
    var restored : IFoo = deserialize(storageBuf, 0);
    outputBuffer[0] = restored.eval();
}
