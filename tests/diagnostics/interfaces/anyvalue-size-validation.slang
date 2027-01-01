// anyvalue-size-validation.slang

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry computeMain -stage compute -conformance "A:IInterface=0" -conformance "B:IInterface=1"

[anyValueSize(8)]
interface IInterface
{
    func doSomething() -> int;
}

//CHECK: error[E41019]: type does not fit in size required by interface
//CHECK: type 'A' does not fit in the size required by its conforming interface.
struct A : IInterface
{
    var a : uint;
    var b : uint;
    var c : uint;
    func doSomething() -> int { return 5; }
}

//CHECK: note: sizeof(A) is 12, limit is 8

struct B : IInterface
{
    func doSomething() -> int { return 6; }
}

//TEST_INPUT: type_conformance B:IInterface = 1

param data : RWStructuredBuffer<IInterface>;
param output : RWStructuredBuffer<int>;

struct Data
{
    var x : float;
    var y : float;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    output[1] = data[0].doSomething();
}
