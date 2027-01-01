//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct A<let I : int>
{
    func f() -> int { return I; }
}

struct B<let U : uint> : IDefaultInitializable
{
    var a : A<U>;
}

func foo<let I : int>(a : A<I>) -> int
{
    return a.f();
}

func bar<let U : uint>(b : B<U>) -> int
{
    return foo(b.a);
    // We previously were inferring the type at which to call `foo` as `U`
    // instead of `int(U)`. This then cause the typechecker to impmediately
    // fail because `U` does not unify with the type of `B<U>`'s `a` member,
    // namely `int(U)`.
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A<1>;
    var b : B<1>;
    b.a = a;
    outputBuffer[dispatchThreadID.x] = bar<1>(b);
}
