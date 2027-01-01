// Regression test for #10751: a user-defined unary operator overload
// (`operator-`, `operator+`, `operator~`, `operator!`) should be usable in
// prefix position without an explicit `__prefix` modifier. Semantic checking
// infers the `__prefix` fixity from the operator name and its unary arity.
//
// Also checks that a binary `operator-(A, A)` declared alongside the unary
// `operator-(A)` is not misinterpreted as a prefix operator.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct A
{
    var x : int;
}

prefix func -(a : A) -> A
{
    var r : A = A(-a.x);
    return r;
}

prefix func ~(a : A) -> A
{
    var r : A = A(~a.x);
    return r;
}

prefix func !(a : A) -> A
{
    var r : A = A(a.x == 0 ? 1 : 0);
    return r;
}

prefix func +(a : A) -> A
{
    var r : A = A(a.x);
    return r;
}

// Binary subtraction must keep working next to the unary `operator-(A)`.
func -(a : A, b : A) -> A
{
    var r : A = A(a.x - b.x);
    return r;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : A = A(5);
    var b : A = A(2);
    outputBuffer[0] = (-a).x;    // -5
    outputBuffer[1] = (~a).x;    // ~5 == -6
    outputBuffer[2] = (!a).x;    // 0
    outputBuffer[3] = (+a).x;    // 5
    outputBuffer[4] = (a - b).x; // 3
    // CHECK: -5
    // CHECK-NEXT: -6
    // CHECK-NEXT: 0
    // CHECK-NEXT: 5
    // CHECK-NEXT: 3
}
