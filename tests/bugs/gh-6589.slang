//TEST:SIMPLE(filecheck=CHECK): -target spirv

// This is a test that checks that we can apply partial specialization to a function
// we won't specialize the function parameters too aggressively. Instead, we will specialize
// the parameters at the same time of specializing the arguments. Otherwise, we could lose
// the chance to specialize the argument.
//
// In this test, `matrix_vector_interfaces` will be fully specialized, otherwise the compile
// will fail because we don't allow opaque type in the existential type. So as long as the target
// spirv code can be generated, we are good.

// CHECK: %main
public interface ITensor<T : IDifferentiable, let D : int>
{
    public func get(idx : int) -> T;

}

public interface IRWTensor<T : IDifferentiable, let D : int> : ITensor<T, D>
{
}


public struct RWTensor<T : IDifferentiable, let D : int> : IRWTensor<T, D>
{
    public var buffer : RWStructuredBuffer<T>;
    public func get(idx : int) -> T { return buffer[idx]; }
}

public struct GradInOutTensor<T : IDifferentiable, let D : int> : IRWTensor<T, D>
{
    public var primal : RWTensor<T, D>;
    public func get(idx : int) -> T { return primal.get(idx); }
}

struct CallData
{
    var weights : GradInOutTensor<float, 3>;
    var biases : GradInOutTensor<float, 2>;
    var _result : RWStructuredBuffer<float>;
}
param call_data : ParameterBlock<CallData>;

func matrix_vector_interfaces(weights : ITensor<float, 2>, biases : ITensor<float, 1>) -> float
{
    return weights.get(0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var _result : float;
    var weights : GradInOutTensor<float, 2>;
    var biases : GradInOutTensor<float, 1>;

    weights.primal.buffer = call_data.weights.primal.buffer;
    biases.primal.buffer = call_data.biases.primal.buffer;

    _result = matrix_vector_interfaces(weights, biases);

    call_data._result[0] = _result;
}
