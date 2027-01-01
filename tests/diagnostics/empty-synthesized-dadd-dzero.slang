//TEST:SIMPLE(diag=CHECK,exit-code=0,non-exhaustive):

// Test that the compiler warns when the user explicitly assigns a custom
// `Differential` type whose own fields are all non-differentiable.  In that
// case the synthesized `dadd`/`dzero` bodies cannot set up any gradient and
// return uninitialized state.

struct MyDiff : IDifferentiable
{
    typealias Differential = MyDiff;
    var flag : int; // non-differentiable field inside the Differential type itself

    [Differentiable]
    static func dzero() -> MyDiff { return MyDiff(0); }

    [Differentiable]
    static func dadd(a : MyDiff, b : MyDiff) -> MyDiff { return MyDiff(0); }
}

struct MyType : IDifferentiable
/*CHECK:
       ^^^^^^ cannot synthesize complete differential method
       ^^^^^^ cannot synthesize a complete 'dzero' for type 'MyType' because its 'Differential' type contains fields that are not differentiable. Provide a user-defined 'dzero' implementation.
       ^^^^^^ cannot synthesize complete differential method
       ^^^^^^ cannot synthesize a complete 'dadd' for type 'MyType' because its 'Differential' type contains fields that are not differentiable. Provide a user-defined 'dadd' implementation.
*/
{
    typealias Differential = MyDiff;
    var id : int;
}
