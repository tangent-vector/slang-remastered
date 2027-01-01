// The initial value of a global variable can open an existential, which needs a temporary for
// the interface-typed value. The temporary is local to the initializer expression: it is not
// another global variable of the module, which would be a global shader parameter.

//TEST:REFLECTION(filecheck=CHECK):-stage compute -entry computeMain -target spirv -no-codegen

interface IFoo
{
    func f() -> int;
}

struct FooImpl : IFoo
{
    var v : int;
    func f() -> int { return v + 1; }
}

func makeFoo(v : int) -> IFoo
{
    var r : FooImpl;
    r.v = v;
    return r;
}

@Strand var gValue : int = makeFoo(3).f();

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = gValue;
}

// The only global shader parameter is `outputBuffer`.
//
// CHECK-NOT: implicit global shader parameter
// CHECK: "parameters": [
// CHECK-NEXT: {
// CHECK-NEXT: "name": "outputBuffer",
// CHECK-NOT: "name":
// CHECK: "globalScope":
