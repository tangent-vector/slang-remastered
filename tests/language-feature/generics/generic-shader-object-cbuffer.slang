//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo
{
    func getVal() -> float;
}
interface IElement
{
    func getElementVal() -> float;
}

struct Elem : IElement
{
    var x : float;
    func getElementVal() -> float
    {
        return x;
    }
}

struct Impl<T1:IElement, T2:IElement> : IFoo
{
    var v1 : float;
    var buffer0 : RWStructuredBuffer<T1>;
    var buffer1 : RWStructuredBuffer<T2>;

    func getVal() -> float
    {
        return buffer0[0].getElementVal() + buffer1[0].getElementVal() + v1;
    }
}

//TEST_INPUT:set cparams = new Params { new Impl<Elem,Elem>{2.0, ubuffer(data=[1.0], stride = 4), ubuffer(data=[2.0], stride = 4)}, 1.0, ubuffer(data=[1.0], stride=4) }
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer

struct Params
{
    var gFoo : ParameterBlock<Impl<Elem, Elem>>;
    var v : float;
    var buffer : RWStructuredBuffer<float>;
}

param cparams : ConstantBuffer<Params>;
param outputBuffer : RWStructuredBuffer<float>;
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK: 7.0
    outputBuffer[0] = cparams.gFoo.getVal() + cparams.v + cparams.buffer[0];
}
