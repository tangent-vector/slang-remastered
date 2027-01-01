//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// A generic function constrained by `T : IFoo` cannot be specialized when the
// inferred argument type does not conform to the required interface. The
// required subtype witness cannot be proven during generic argument solving, so
// the call should report a focused non-conformance diagnostic naming the
// offending argument type and interface rather than the generic fallback.

interface IFoo
{
    func get() -> int;
}

func f<T : IFoo>(x : T) {}

struct Bar {}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var b : Bar;
    f(b);
/*CHECK:
     ^ type argument doesn't conform to interface
     ^ type argument 'Bar' does not conform to the required interface 'IFoo'
*/
}
