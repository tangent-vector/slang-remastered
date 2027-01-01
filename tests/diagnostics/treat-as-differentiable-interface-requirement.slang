//TEST:SIMPLE(diag=CHECK):

// Test that [TreatAsDifferentiable] cannot be applied to interface requirements.

interface IFoo
{
    [TreatAsDifferentiable]
/*CHECK:
     ^^^^^^^^^^^^^^^^^^^^^ [TreatAsDifferentiable] cannot be applied to interface requirement
     ^^^^^^^^^^^^^^^^^^^^^ '[TreatAsDifferentiable]' cannot be applied to an interface requirement; it can only be applied to concrete function definitions.
*/
    func compute(x : float) -> float;
}

// OK: [TreatAsDifferentiable] on a concrete function is fine.
[TreatAsDifferentiable]
func bar(x : float) -> float
{
    return x * x;
}

interface IBar
{
    [TreatAsDifferentiable]
/*CHECK:
     ^^^^^^^^^^^^^^^^^^^^^ [TreatAsDifferentiable] cannot be applied to interface requirement
     ^^^^^^^^^^^^^^^^^^^^^ '[TreatAsDifferentiable]' cannot be applied to an interface requirement; it can only be applied to concrete function definitions.
*/
    func genericReq<T : IFloat>(x : T) -> float;
}

// OK: [TreatAsDifferentiable] on a concrete generic function is fine.
[TreatAsDifferentiable]
func genericBar<T : IFloat>(x : T) -> float
{
    return x.toFloat();
}

struct Impl : IFoo
{
    // OK: [TreatAsDifferentiable] on a concrete method implementing an interface is fine.
    [TreatAsDifferentiable]
    func compute(x : float) -> float
    {
        return x;
    }
}

struct Impl2
{
    // OK: [TreatAsDifferentiable] on a concrete generic method is fine.
    [TreatAsDifferentiable]
    func genericMethod<T : IFloat>(x : T) -> float
    {
        return x.toFloat();
    }
}
