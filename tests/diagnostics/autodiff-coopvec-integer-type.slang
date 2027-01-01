//TEST:SIMPLE(diag=CHECK):

// Floating-point CoopVec types are differentiable, but integer CoopVec types should not be.

// Non-float32 CoopVec element types covered by __BuiltinFloatingPointType should be accepted.
[Differentiable]
func halfParam(x : CoopVec<half, 4>) -> CoopVec<half, 4>
{
    return x + x;
}

[Differentiable]
func doubleParam(x : CoopVec<double, 4>) -> CoopVec<double, 4>
{
    return x + x;
}

// Returning an integer CoopVec from a differentiable function should fail once AD tries to
// form the integer CoopVec differential pair.
[Differentiable]
func intReturn(x : CoopVec<float, 4>) -> CoopVec<int, 4>
{
    return CoopVec<int, 4>(1);
}

// Passing an integer CoopVec as a differentiable input should fail before AD translation.
[Differentiable]
func intParam(x : CoopVec<int, 4>) -> CoopVec<float, 4>
{
    return CoopVec<float, 4>(1.0);
}

// Reverse-mode should reject unsigned integer CoopVec inputs for the same reason.
[BackwardDifferentiable]
func uintParam(x : CoopVec<uint, 4>, y : float) -> float
{
    return y * y;
}

func useIntReturn(x : CoopVec<float, 4>)
{
    let pair = diffPair(x, CoopVec<float, 4>(1.0));
    let result: DifferentialPair<CoopVec<int, 4>> = fwd_diff(intReturn)(pair);
//CHECK:        ^^^^^^^^^^^^^^^^ type argument doesn't conform to interface
//CHECK:        ^^^^^^^^^^^^^^^^ type argument 'CoopVec<int, 4>' does not conform to the required interface 'IDifferentiable'
}

func useIntParam()
{
    let pair = DifferentialPair<CoopVec<int, 4>>(CoopVec<int, 4>(1), CoopVec<int, 4>(0));
//CHECK:       ^^^^^^^^^^^^^^^^ type argument doesn't conform to interface
//CHECK:       ^^^^^^^^^^^^^^^^ type argument 'CoopVec<int, 4>' does not conform to the required interface 'IDifferentiable'
    let result = fwd_diff(intParam)(pair);
}

func useUIntParam(y : float)
{
    var xPair = DifferentialPair<CoopVec<uint, 4>>(CoopVec<uint, 4>(1), CoopVec<uint, 4>(0));
//CHECK:        ^^^^^^^^^^^^^^^^ type argument doesn't conform to interface
//CHECK:        ^^^^^^^^^^^^^^^^ type argument 'CoopVec<uint, 4>' does not conform to the required interface 'IDifferentiable'
    var yPair = diffPair(y, 0.0);
    bwd_diff(uintParam)(xPair, yPair, 1.0);
}
