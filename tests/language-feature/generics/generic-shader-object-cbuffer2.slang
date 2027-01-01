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
//TEST_INPUT:set gFoo = new Impl<Elem,Elem>{2.0, ubuffer(data=[1.0], stride = 4), ubuffer(data=[2.0], stride = 4)}
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
//TEST_INPUT:set v = 1.0;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(@Uniform gFoo : ParameterBlock<Impl<Elem, Elem>>,
                 @Uniform v : float,
                 @Uniform outputBuffer : RWStructuredBuffer<float>)
{
    // CHECK: 6.0
    outputBuffer[0] = gFoo.getVal() + v;
}
