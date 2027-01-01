//TEST:SIMPLE(diag=CHECK):

struct DiffT : IDifferentiable
{
    var f : float;
}
struct NoDiffField
{
    var fp : DiffT;
}

[BackwardDifferentiable]
func g(x : float) -> float
{
    var obj : NoDiffField;
    obj.fp.f = x * x; // Error, this location cannot hold derivative.
//CHECK:     ^ derivative is lost during assignment
//CHECK:     ^ derivative is lost during assignment to non-differentiable location, use 'detach()' to clarify intention.
    return obj.fp.f;
}

[BackwardDifferentiable]
func diffOut(x : inout float)
{
    x = 2;
}

func noDiffFunc(x : float) -> float
{
    return 0.0;
}

[BackwardDifferentiable]
func h(x : float) -> float
{
    var obj : NoDiffField;
    obj.fp.f = detach(x * x); // OK.
    obj.fp.f = noDiffFunc(x); // OK.
    diffOut(obj.fp.f); // Error.
//CHECK:           ^ derivative is lost passing non-differentiable location
//CHECK:           ^ derivative is lost when passing a non-differentiable location to an `out` or `inout` parameter, consider passing a temporary variable instead.
    return obj.fp.f;
}
