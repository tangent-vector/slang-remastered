//TEST:SIMPLE(diag=CHECK):

// Test that [MaybeDifferentiable] can only be applied to interface requirements.

interface IFoo
{
    // OK: [MaybeDifferentiable] on an interface requirement is fine.
    [MaybeDifferentiable]
    func compute(x : float) -> float;
}

[MaybeDifferentiable]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^^ [MaybeDifferentiable] cannot be applied to non-interface requirement
 ^^^^^^^^^^^^^^^^^^^ '[MaybeDifferentiable]' cannot be applied to non-interface requirement; it can only be applied to interface requirements.
*/
func bar(x : float) -> float
{
    return x * x;
}

struct MyType
{
[MaybeDifferentiable]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^^ [MaybeDifferentiable] cannot be applied to non-interface requirement
 ^^^^^^^^^^^^^^^^^^^ '[MaybeDifferentiable]' cannot be applied to non-interface requirement; it can only be applied to interface requirements.
*/
    func compute(x : float) -> float
    {
        return x;
    }
}

interface IBar
{
    // OK: [MaybeDifferentiable] on a generic interface requirement is fine.
    [MaybeDifferentiable]
    func genericReq<T : IFloat>(x : T) -> float;
}

[MaybeDifferentiable]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^^ [MaybeDifferentiable] cannot be applied to non-interface requirement
 ^^^^^^^^^^^^^^^^^^^ '[MaybeDifferentiable]' cannot be applied to non-interface requirement; it can only be applied to interface requirements.
*/
func genericBar<T : IFloat>(x : T) -> T
{
    return T(x);
}

struct MyType2
{
[MaybeDifferentiable]
/*CHECK:
 ^^^^^^^^^^^^^^^^^^^ [MaybeDifferentiable] cannot be applied to non-interface requirement
 ^^^^^^^^^^^^^^^^^^^ '[MaybeDifferentiable]' cannot be applied to non-interface requirement; it can only be applied to interface requirements.
*/
    func genericMethod<T : IFloat>(x : T) -> T
    {
        return T(x);
    }
}
