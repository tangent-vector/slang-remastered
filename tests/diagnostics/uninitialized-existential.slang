//TEST:SIMPLE(diag=CHECK):-target spirv -entry computeMain -stage compute -o no-type-conformance.hlsl

interface IFoo
{
	func get() -> float;
}

func foo()
{
	var obj : IFoo;
	obj.get();
//CHECK:^ cannot dispatch on uninitialized interface
//CHECK:^ Cannot dynamically dispatch on potentially uninitialized interface object 'IFoo'.
//CHECK:^ cannot dispatch on uninitialized interface
//CHECK:^ Cannot dynamically dispatch on potentially uninitialized interface object 'IFoo'.
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    foo();
}
