// Test that differentiating a generic function without IDifferentiable constraint produces an error.

//TEST:SIMPLE(diag=CHECK):

func genericFunc<T>(val : T, x : float) -> float
{
    return x * x;
}

[ForwardDifferentiable]
func caller(x : float) -> float
{
    return genericFunc<float>(x, x);
//CHECK:                     ^ derivative cannot be propagated through call to non-forward-differentiable function `genericFunc`, use 'no_diff' to clarify intention.
//CHECK:                     ^ derivative cannot be propagated through non-differentiable call
}
