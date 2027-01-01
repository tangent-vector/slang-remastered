// A field initializer that opens an existential needs a temporary for the interface-typed value.
// The temporary is local to the initializer expression: it is not another field of the `struct`,
// so the layout of the `struct` and the parameters of its synthesized constructor are those of
// the declared fields.

//TEST:COMPARE_COMPUTE(filecheck-buffer=BUF, targets=vk):-output-using-type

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

// HLSL: struct Simple_0
// HLSL-NEXT: {
// HLSL-NEXT: int a_{{[0-9]+}};
// HLSL-NEXT: int x_{{[0-9]+}};
// HLSL-NEXT: int b_{{[0-9]+}};
// HLSL-NEXT: };
struct Simple
{
    var a : int = 1;
    var x : int = makeFoo(3).f();
    var b : int = 2;
}

struct WithExplicitInit
{
    var x : int = makeFoo(10).f();
    var y : int;
    init(v : int) { y = v; }
}

struct Generic<T>
{
    var t : T;
    var x : int = makeFoo(20).f();
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var s : Simple = Simple();
    // BUF: 4
    outputBuffer[0] = s.x;
    // BUF-NEXT: 3
    outputBuffer[1] = s.a + s.b;

    // The synthesized constructor takes one argument per declared field.
    var s2 : Simple = Simple(5, 6, 7);
    // BUF-NEXT: 18
    outputBuffer[2] = s2.a + s2.x + s2.b;

    // BUF-NEXT: 12
    outputBuffer[3] = sizeof(Simple);

    var e : WithExplicitInit = WithExplicitInit(100);
    // BUF-NEXT: 111
    outputBuffer[4] = e.x + e.y;

    var g : Generic<int> = Generic<int>(1000);
    // BUF-NEXT: 1021
    outputBuffer[5] = g.x + g.t;

    // BUF-NEXT: 8
    outputBuffer[6] = sizeof(Generic<int>);
}
