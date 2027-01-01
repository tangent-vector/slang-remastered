

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo : IDefaultInitializable
{
    associatedtype Bar : IFoo;
}


struct FooPair<T : IFoo> : IFoo, IDefaultInitializable
{
    var a : T;
    var b : T.Bar;

    typealias Bar = FooPair<T.Bar>;
}


struct ConcreteFoo : IFoo
{
    typealias Bar = ConcreteFoo;

    var x : float;
}

func test(pair : FooPair<ConcreteFoo>.Bar)
{
    var pair : FooPair<ConcreteFoo>.Bar = pair;
    pair.a.x = 1.0;
    pair.b.x = 2.0;

    outputBuffer[0] = pair.a.x + pair.b.x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var pair : FooPair<ConcreteFoo>.Bar;
    test(pair);
}
