//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name outputBuffer
//TEST_INPUT:type_conformance A:IFoo=0
//TEST_INPUT:type_conformance B:IFoo=1

param outputBuffer : RWStructuredBuffer<int>;
interface IFoo
{
    associatedtype T : IFoo;
    func getT() -> T;
    func doSomething();
}

func createA() -> A { return A(); }
func createB() -> B { return B(); }
param gB : ParameterBlock<B>;
func user()
{
    var a : IFoo = createDynamicObject<IFoo>(0, 0);
    var b : IFoo = createDynamicObject<IFoo>(1, 0);
    test(a.getT(), b);
    test(a, gB.getT());
}
func test<T:IFoo>(a : T, b : IFoo) -> B
{
    a.doSomething();
    b.doSomething();
    return B();
}
struct B :IFoo
{
    var a : A;
    typealias T = A;
    func getT() -> T { return T();}
    func doSomething()
    {
        outputBuffer[0] = 1;
    }
}
struct A : IFoo
{
    typealias T = B;
    func getT() -> T { return T();}
    func doSomething()
    {
        outputBuffer[0] = 1;
    }
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    user();
}
