//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type


interface IFoo
{
    associatedtype FooType : IFoo;
}

extension float : IFoo
{
    typealias FooType = float;
}

extension<T:IFoo, let N:int> Array<T, N> : IFoo
{
    typealias FooType = Array<T.FooType, N>;
}

extension<T:IFoo, let N:int> vector<T, N> : IFoo
{
    typealias FooType = vector<T.FooType, N>;
}

extension<T:IFoo, let N:int, let M:int> matrix<T, N, M> : IFoo
{
    typealias FooType = matrix<T.FooType, N, M>;
}

struct WrappedBuffer<T : IFoo>
{
    var buffer : StructuredBuffer<T>;
    var shape : int;

    func get(idx : int) -> T { return buffer[idx]; }
}


struct GradInBuffer<T : IFoo>
{
    var wrapBuffer : WrappedBuffer<T.FooType>;
}

struct CallData
{
    var grad_in1 : GradInBuffer<float[2]>;
    var grad_in2 : GradInBuffer<vector<float, 2>>;
    var grad_in3 : GradInBuffer<float2x2>;
}


//TEST_INPUT: set call_data.grad_in1.wrapBuffer.buffer = ubuffer(data=[1.0 2.0 3.0 4.0], stride=4);
//TEST_INPUT: set call_data.grad_in2.wrapBuffer.buffer = ubuffer(data=[5.0 6.0 7.0 8.0], stride=4);
//TEST_INPUT: set call_data.grad_in3.wrapBuffer.buffer = ubuffer(data=[1.0 2.0 3.0 4.0 5.0 6.0 7.0 8.0], stride=4);
param call_data : ParameterBlock<CallData>;


//TEST_INPUT:ubuffer(data=[0.0 0.0 0.0 0.0 0.0 0.0 0.0], stride=4):out, name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var data1 : float[2] = call_data.grad_in1.wrapBuffer.buffer[0];
    var data2 : float[2] = call_data.grad_in1.wrapBuffer.get(1);
    outputBuffer[0] = data1[0];
    outputBuffer[1] = data2[0];

    var data3 : vector<float, 2> = call_data.grad_in2.wrapBuffer.buffer[0];
    var data4 : vector<float, 2> = call_data.grad_in2.wrapBuffer.get(1);
    outputBuffer[2] = data3[0];
    outputBuffer[3] = data4[0];

    var data5 : float2x2 = call_data.grad_in3.wrapBuffer.buffer[0];
    var data6 : float2x2 = call_data.grad_in3.wrapBuffer.get(1);
    outputBuffer[4] = data5[0][0];
    outputBuffer[5] = data6[0][0];
}
