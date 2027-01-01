//TEST:SIMPLE(diag=diag,exit-code=0):

struct MyStruct<T> where T: __BuiltinFloatingPointType
{
    var a : float;
    init(a : float) { this.a = a;}

    [Differentiable]
    func eval(x : T) -> T
    {
        return exp(x * T(a) * T(a));
//diag:                  ^ no derivative for member on non-differentiable struct
//diag:                  ^ There is no derivative calculated for member 'a' because the parent struct is not differentiable.
//diag:                         ^ no derivative for member on non-differentiable struct
//diag:                         ^ There is no derivative calculated for member 'a' because the parent struct is not differentiable.
    }

    [Differentiable]
    [NoDiffThis]
    func eval1(x : T) -> T
    {
        return exp(x * T(a) * T(a));
    }
}

[Differentiable]
func evalFunc(x : float) -> float
{
    var s : MyStruct<float> = MyStruct<float>(x);
    return s.eval(x) + s.eval1(x);
}

param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint)
{
    var x = diffPair(2.0f);
    bwd_diff(evalFunc)(x, 1.0f);

    output[0] = x.d;
}
