// Dereferencing a uniform pointer to an interface type and dispatching a method
// through it. The pointer targets a buffer containing a serialized existential
// value (tag + data), and the compiler rewrites the load via
// CastInterfaceToTaggedUnionPtr to recover the concrete type at runtime.
//
// The existing existential-ptr.slang test covers Vulkan only. This test extends
// coverage to additional backends.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo
{
    func getVal() -> int;
}

struct Foo : IFoo
{
    var val : int;
    func getVal() -> int { return val; }
}

struct Bar : IFoo
{
    var val : float;
    func getVal() -> int { return int(val) + 1; }
}

// Buffer encodes a serialized Bar existential: tag=2, data=2.0f.
// Bar::getVal returns (int)2.0 + 1 = 3.
//TEST_INPUT: set pFoo = ubuffer(data=[0 0 2 0 2.0f], stride=4);
//TEST_INPUT: type_conformance Foo:IFoo = 1;
//TEST_INPUT: type_conformance Bar:IFoo = 2;
param pFoo : IFoo*;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Dereference the pointer and dispatch through the interface.
    // CHECK: 3
    outputBuffer[0] = pFoo->getVal();
}
