//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// When a single generic parameter must unify against two conflicting arguments,
// constraint solving fails with no consistent value for the parameter. This
// previously produced the generic fallback; it should now report a focused
// unification conflict naming the parameter and both conflicting candidates,
// for both type parameters (no common type) and value parameters (two different
// required values).

struct A
{
}
struct B
{
}

func foo<T>(a : T, b : T)
{
}

func bar<let N : int>(a : int[N], b : int[N])
{
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var a : A;
    var b : B;
    foo(a, b);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'A' and 'B'
*/

    var x : int[3];
    var y : int[4];
    bar(x, y);
/*CHECK: cannot deduce generic argument for 'N': conflicting requirements '3' and '4'
*/
}
