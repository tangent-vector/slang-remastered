// Generic interface inheritance: IDerived<T> extends IBase<T>. Methods
// inherited from the base interface are dispatched correctly through
// the derived interface's existential type.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IBase<T : IArithmetic>
{
    func getValue() -> T;
}

interface IDerived<T : IArithmetic> : IBase<T>
{
    func transform(input : T) -> T;
}

struct Adder : IDerived<float>
{
    var v : float;
    func getValue() -> float { return v; }
    func transform(input : float) -> float { return input + v; }
}

struct Scaler : IDerived<float>
{
    var v : float;
    func getValue() -> float { return v * 2.0; }
    func transform(input : float) -> float { return input * v; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var id : int = tid.x;

    var obj : IDerived<float>;
    if (id == 0)
        obj = Adder(10.0);
    else
        obj = Scaler(10.0);

    // Inherited method from IBase<float>, dispatched through IDerived<float>
    // Adder(10).getValue() = 10
    outputBuffer[0] = obj.getValue();
    // CHECK: 10.0
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:

    // Own method from IDerived<float>
    // Adder(10).transform(5) = 5 + 10 = 15
    outputBuffer[1] = obj.transform(5.0);
    // CHECK: 15.0
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:

    // Chain: inherited + own method
    // Adder(10).transform(Adder(10).getValue()) = transform(10) = 10 + 10 = 20
    outputBuffer[2] = obj.transform(obj.getValue());
    // CHECK: 20.0
}
