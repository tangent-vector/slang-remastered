//TEST:SIMPLE(diag=CHECK):

// Differentiating a method bound to an instance, as `fwd_diff(obj.method)`, is
// rejected: a [Differentiable] function that takes the instance and calls the
// method is differentiated instead.

interface ICurve
{
    [Differentiable]
    func eval(t : float) -> float;
}

struct Foo
{
    var x : float;

    [Differentiable]
    [NoDiffThis]
    func compute(t : float) -> float { return x * t; }

    [Differentiable]
    [NoDiffThis]
    func compute(t : float2) -> float { return x * t.x; }

    [Differentiable]
    static func scale(t : float) -> float { return 2.0 * t; }

    // A derivative attribute names a method of the same type.
    [ForwardDerivativeOf(scale)]
    static func scaleFwd(t : DifferentialPair<float>) -> DifferentialPair<float>
    {
        return diffPair(2.0 * t.p, 2.0 * t.d);
    }

    [Differentiable]
    [NoDiffThis]
    func useImplicitThis(t : float) -> float
    {
        return __fwd_diff(compute)(diffPair(t, 1.0)).d;
//CHECK:                  ^^^^^^^ non-static function reference not allowed
//CHECK:                  ^^^^^^^ non-static function reference 'compute' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
    }

    [Differentiable]
    [NoDiffThis]
    func useThis(t : float) -> float
    {
        return __fwd_diff(this.compute)(diffPair(t, 1.0)).d;
//CHECK:                       ^^^^^^^ non-static function reference not allowed
//CHECK:                       ^^^^^^^ non-static function reference 'compute' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
    }
}

// A derivative attribute names a method, so an explicit `this` is accepted.
struct Scaled
{
    var scale : float;

    [NoDiffThis]
    func eval(x : float) -> float { return scale * x * x; }

    [NoDiffThis]
    [ForwardDerivativeOf(this.eval)]
    func evalForward(x : DifferentialPair<float>) -> DifferentialPair<float>
    {
        return diffPair(scale * x.p * x.p, scale * 2.0 * x.p * x.d);
    }
}

// Through an instance, only the static overload can be differentiated.
struct Mixed
{
    [Differentiable]
    static func compute(t : float) -> float { return t * t; }

    [Differentiable]
    [NoDiffThis]
    func compute(t : float2) -> float { return t.x; }
}

func testMixed(mixed : Mixed) -> float
{
    return __fwd_diff(mixed.compute)(diffPair(3.0, 1.0)).d;
}

func test()
{
    var foo : Foo;
    foo.x = 1.0;
    __fwd_diff(foo.compute)(DifferentialPair<float>(1.0, 1.0));
//CHECK:           ^^^^^^^ non-static function reference not allowed
//CHECK:           ^^^^^^^ non-static function reference 'compute' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.

    __fwd_diff(__fwd_diff(foo.compute))(diffPair(diffPair(1.0, 1.0), diffPair(1.0, 0.0)));
//CHECK:                      ^^^^^^^ non-static function reference not allowed
//CHECK:                      ^^^^^^^ non-static function reference 'compute' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.

    // A static method may still be referenced through an instance.
    __fwd_diff(foo.scale)(DifferentialPair<float>(1.0, 1.0));
}

func testGeneric<C : ICurve>(c : C, t : float) -> float
{
    var p = diffPair(t);
    __bwd_diff(c.eval)(p, 1.0);
//CHECK:         ^^^^ non-static function reference not allowed
//CHECK:         ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
    return __fwd_diff(c.eval)(diffPair(t, 1.0)).d;
//CHECK:                ^^^^ non-static function reference not allowed
//CHECK:                ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}

func testExistential(c : ICurve, t : float) -> float
{
    return __fwd_diff(c.eval)(diffPair(t, 1.0)).d;
//CHECK:                ^^^^ non-static function reference not allowed
//CHECK:                ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}

struct GenericOverloads
{
    [Differentiable]
    [NoDiffThis]
    func eval<T>(x : float) -> float { return x * x; }

    [Differentiable]
    [NoDiffThis]
    func eval<T>(x : float2) -> float { return x.x * x.y; }
}

func testUnspecializedGenericOverloads(s : GenericOverloads) -> float
{
    return __fwd_diff(s.eval)(diffPair(1.0, 1.0)).d;
//CHECK:                ^^^^ non-static function reference not allowed
//CHECK:                ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}

// Explicit generic arguments specialize both overloads. Ordinary parameter types
// still need overload resolution, so the operand is an OverloadedExpr2.
func testSpecializedOverloads(s : GenericOverloads) -> float
{
    return __fwd_diff(s.eval<float>)(diffPair(1.0, 1.0)).d;
//CHECK:                ^^^^ non-static function reference not allowed
//CHECK:                ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}

func testSpecializedBackwardOverloads(s : GenericOverloads)
{
    var x = diffPair(1.0);
    __bwd_diff(s.eval<float>)(x, 1.0);
//CHECK:         ^^^^ non-static function reference not allowed
//CHECK:         ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}

func testNestedSpecializedOverloads(s : GenericOverloads) -> float
{
    var x = diffPair(diffPair(1.0, 1.0), diffPair(1.0, 0.0));
    return __fwd_diff(__fwd_diff(s.eval<float>))(x).d.d;
//CHECK:                           ^^^^ non-static function reference not allowed
//CHECK:                           ^^^^ non-static function reference 'eval' is not allowed here; differentiate a [Differentiable] function that takes the instance as a parameter and calls it instead.
}
