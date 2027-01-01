//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// Test that error 30310 is emitted when [DerivativeMember] is applied
// to a member whose type is not differentiable.

struct MyDiff : IDifferentiable
{
    typealias Differential = MyDiff;
    var dx : float;

    [Differentiable]
    static func dzero() -> MyDiff { return MyDiff(0.0); }

    [Differentiable]
    static func dadd(a : MyDiff, b : MyDiff) -> MyDiff { return MyDiff(a.dx + b.dx); }
}

struct MyType : IDifferentiable
{
    typealias Differential = MyDiff;

    [DerivativeMember(MyDiff.dx)]
    var x : float;

    [DerivativeMember(MyDiff.dx)]
/*CHECK:
     ^^^^^^^^^^^^^^^^ type is not differentiable
     ^^^^^^^^^^^^^^^^ type 'int' is not differentiable.
*/
    var notDiff : int;

    [Differentiable]
    static func dzero() -> MyDiff { return MyDiff.dzero(); }

    [Differentiable]
    static func dadd(a : MyDiff, b : MyDiff) -> MyDiff { return MyDiff.dadd(a, b); }
}
