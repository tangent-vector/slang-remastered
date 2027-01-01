// Regression test for https://github.com/shader-slang/slang/issues/11648
//
// A bitwise/shift operator (`& | ^ << >>`) on a floating-point operand has no integer
// interpretation. The builtin-operator fast path now emits a dedicated error instead of letting it
// fall through to a confusing `ambiguous call`/`no overload` (#11648, regression of #11493).
// Front-end error, target-independent; `non-exhaustive` ignores the cascading errors.
//TEST:SIMPLE(diag=CHECK,non-exhaustive):

func test(
    a : float,
    b : float,
    d0 : double,
    d1 : double,
    i : int,
    v0 : float3,
    v1 : float3,
    m0 : float2x2,
    m1 : float2x2,
    h0 : half,
    h1 : half)
{
    var r0 : float = a | b;
    //CHECK: requires integer operands
    var r1 : float = a & b;
    //CHECK: requires integer operands
    var r2 : float = a ^ b;
    //CHECK: requires integer operands
    var r3 : float = a << b;
    //CHECK: requires integer operands
    var r4 : float = a | i; // mixed float/int promotes to float
    //CHECK: requires integer operands
    var r5 : double = d0 | d1;
    //CHECK: requires integer operands
    var r6 : half = h0 ^ h1; // 16-bit float element is still floating-point
    //CHECK: requires integer operands
    var r7 : float3 = v0 | v1; // component-wise float vector
    //CHECK: requires integer operands
    var r8 : float2x2 = m0 | m1; // component-wise float matrix
    //CHECK: requires integer operands
    // Mixed-type shifts skip common-type promotion but are still rejected (#11648).
    var r9 : float = a << i; // float << int
    //CHECK: requires integer operands
    var r10 : int = i << a; // int << float
    //CHECK: requires integer operands
    var r11 : float = ~a; // unary `~` rejected by the same diagnostic
    //CHECK: requires integer operands
    var r12 : int = a | b; // result/target type is irrelevant; the operand element type drives it
    //CHECK: requires integer operands

    // The original confusing symptoms must be gone.
    //CHECK-NOT: ambiguous
    //CHECK-NOT: no overload
}
