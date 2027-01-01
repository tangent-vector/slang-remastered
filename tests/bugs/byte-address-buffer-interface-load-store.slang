// Test that using ByteAddressBuffer.Load<T>/Store<T> with an interface type
// emits a diagnostic instead of crashing the compiler.
// GitHub issue: #10376

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage compute -entry computeMain -conformance "ImplA:IFoo=1"

[anyValueSize(8)]
interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v; }
}

param byteBuffer : RWByteAddressBuffer;
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : ImplA;
    a.v = 7.0;
    var fooA : IFoo = a;
    byteBuffer.Store<IFoo>(0, fooA);

    var loaded : IFoo = byteBuffer.Load<IFoo>(0);
    outputBuffer[0] = loaded.getValue();
}

// CHECK: error[E33180]
