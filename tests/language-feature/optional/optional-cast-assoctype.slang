//TEST:SIMPLE(filecheck=CHECK):-target spirv

// Regression test for issue #7406: the associated-type case.
// Optional<T> should implicitly coerce to Optional<IFoo> when the inner type
// is an associated type constrained to IFoo (i.e. an abstract type witness,
// not a concrete struct). This is the second `///<--- THIS` site in the issue.

interface IFoo
{
    func get() -> int;
}

interface IFooUser
{
    // Associated type whose value type is only known to conform to IFoo.
    associatedtype FooConcrete : IFoo;
    func getFoo() -> Optional<FooConcrete>;
}

// A concrete user that binds FooConcrete to a real struct.
struct FooImpl : IFoo
{
    var x : int;
    func get() -> int { return x; }
}

struct FooUser : IFooUser
{
    typealias FooConcrete = FooImpl;
    func getFoo() -> Optional<FooConcrete> { var f : FooImpl = FooImpl(7); return f; }
}

// The coercion under test: Optional<This.FooConcrete> -> Optional<IFoo>,
// where FooConcrete is an abstract associated type bounded by IFoo.
func castAssocType<This : IFooUser>(user : This) -> Optional<IFoo>
{
    return user.getFoo(); // implicit coercion: Optional<This.FooConcrete> -> Optional<IFoo>
}

// CHECK-NOT: error[
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
}
