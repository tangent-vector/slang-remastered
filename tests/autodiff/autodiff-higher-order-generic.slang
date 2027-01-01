// Test higher-order forward differentiation of a generic function
// where the generic type parameter is used as the function parameter type.

//TEST:INTERPRET(filecheck=CHECK):

[ForwardDifferentiable]
func genericPow4<T : IDifferentiable & IFloat>(x : T) -> T
{
    return x * x * x * x;
}

// First derivative wrapper.
[ForwardDifferentiable]
func dGenericPow4(x : float) -> float
{
    return fwd_diff(genericPow4<float>)(DifferentialPair<float>(x, 1.0)).d;
}

func main()
{
    // f(x) = x^4
    // f'(x) = 4*x^3
    // f''(x) = 12*x^2
    // f''(2) = 12 * 4 = 48
    let result = fwd_diff(dGenericPow4)(DifferentialPair<float>(2.0, 1.0)).d;
    // CHECK: 48.0
    printf("%f\n", result);
}
