//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

public interface ITest {
    public func testIn(a : int);
    public func testOut(b : out int);
}

public struct TestImpl : ITest {
    // CHECK: error[E38108]
    public func testIn(a : out int) {
        a = 5;
    }
    // CHECK: error[E38108]
    public func testOut(b : int) {
        b = 6;
    }
}

param output : RWStructuredBuffer<int>;

func doSomething<T>(data : T) where T : ITest {
    var a : int = 516;
    data.testIn(a);
    var b : int = 687;
    data.testOut(b);

    output[0] = a;
    output[1] = b;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var data : TestImpl;
    doSomething(data);
}