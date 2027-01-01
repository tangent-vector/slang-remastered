//TEST:SIMPLE(filecheck=CHECK):-target spirv

// Regression test for issue #7406: Optional<T> should implicitly coerce to
// Optional<U> when T is coercible to U in function return position.

interface IFoo
{
    func get() -> int;
}

struct FooImpl : IFoo
{
    var x : int;
    func get() -> int { return x; }
}

// Concrete -> interface coercion in function return position (the main issue #7406 case)
func castToInterface(v : Optional<FooImpl>) -> Optional<IFoo>
{
    return v; // implicit coercion: Optional<FooImpl> -> Optional<IFoo>
}

// Generic version
func wrapGeneric<T : IFoo>(v : Optional<T>) -> Optional<IFoo>
{
    return v; // implicit coercion: Optional<T> -> Optional<IFoo>
}

// Numeric promotion in function return position
func promoteToFloat(v : Optional<int>) -> Optional<float>
{
    return v; // implicit coercion: Optional<int> -> Optional<float>
}

// CHECK-NOT: error[
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
}
