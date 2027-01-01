//TEST:INTERPRET(filecheck=CHECK):

// A generic `where T == U` equality constraint must be usable in *both*
// directions -- a `T` where a `U` is expected and a `U` where a `T` is expected.
// This mirrors the interface-level `__constraint A == B` form
// (see tests/language-feature/interfaces/derived-interface-constraint-equal-assoc.slang);
// the two are different surface/discovery paths but must agree on behavior.

struct X
{
    var v : int;
}

func asU<T, U>(t : T, u : U) -> U where T == U
{
    return t; // T used where U is expected
}

func asT<T, U>(t : T, u : U) -> T where T == U
{
    return u; // U used where T is expected
}

func main()
{
    var a : X;
    a.v = 5;
    var b : X;
    b.v = 8;
    // CHECK: 5 8
    printf("%d %d\n", asU(a, b).v, asT(a, b).v);
}
