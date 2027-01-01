// Test that the override behavior around extensions and generic extensions works as expected.

// When there are multiple ways for a type to conform to an interface, then the expected behavior
// is that:
// 1. If the type directly implements an interface, use that conformance.
// 2. Otherwise, if there is a direct extension on the type that makes it conform to the interface, use that
//    extension.
// 3. Otherwise, if there is a generic extension that makes the type conform to the interface, use that.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
interface IFoo
{
    func getVal() -> int;
}

interface IBar
{
    func getValPlusOne() -> int;
}

interface IBaz
{
    func getValPlusTwo() -> int;
}

struct MyInt
{
    var v : int;
}

extension MyInt : IFoo
{
    func getVal() -> int { return v; }
}

extension MyInt : IBar
{
    func getValPlusOne() -> int { return this.getVal() + 2; }
}

extension<T: IFoo> T : IBar
{
    func getValPlusOne() -> int { return this.getVal() + 1; }
}

func helper1<T:IBar>(v : T) -> int{ return v.getValPlusOne();}
func helper2<T:IFoo>(v : T) -> int{ return v.getValPlusOne();}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : MyInt = MyInt(1);

    // CHECK: 3
    outputBuffer[0] = v.getValPlusOne(); // should call MyInt::ext::getValPlusOne();

    // CHECK: 3
    outputBuffer[1] = helper1(v); // should call MyInt::ext::getValPlusOne();

    // CHECK: 2
    outputBuffer[2] = helper2(v); // should call T::ext::getValPlusOne();
}