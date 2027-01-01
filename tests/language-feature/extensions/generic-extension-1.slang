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

struct MyInt { var v : int; }

extension MyInt : IFoo
{
    func getVal() -> int { return v; }
}

// Since MyInt:IFoo, the following extension will make MyInt:IBar.
extension<T: IFoo> T : IBar
{
    func getValPlusOne() -> int { return this.getVal() + 1; }
}

// Since MyInt:IBar, the following extension will make MyInt:IBaz.
extension<T: IBar> T : IBaz
{
    func getValPlusTwo() -> int { return this.getValPlusOne() + 1; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : MyInt = MyInt(1);

    // Check that the extensions applied to MyInt correctly, i.e.
    // MyInt.getValPlusTwo() eixsts.

    // CHECK: 3
    outputBuffer[0] = v.getValPlusTwo();
}