//TEST:SIMPLE(diag=CHECK,exit-code=0):

// A `?:` in a generic array size is folded once its operands are substituted. When the condition
// is constant, the size is the selected operand even if the other operand does not fold. For
// example, in `S<true, 32>` the size `B ? 1 : (1 << N)` is 1, although `1 << 32` is
// target-defined and stays unfolded. The array type must then be `float[1]`, so that it matches
// a `float[1]` declared directly.
//
// None of the cases may produce a diagnostic: the test runs in exhaustive mode with no
// annotations.

struct S<let B : bool, let N : int>
{
    var a : float[B ? 1 : (1 << N)];
}

func selectsTrueArm(s : S<true, 32>)
{
    var x : float[1] = s.a;
}

func selectsFalseArm(s : S<false, 3>)
{
    var x : float[8] = s.a;
}
