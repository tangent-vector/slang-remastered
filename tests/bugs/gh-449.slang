// gh-449.slang
//TEST:SIMPLE(diag=CHK):

// Issue when dealing with binary operations that
// mix scalars with vectors that have a different
// element type.

struct S { var dummy : int; }

func foo(s : S);

func main()
{
    // This works fine right now. The `uint` gets converted to a
    // `float`, and then we do the addition.
    var a : float2 = float2(1, 2);
    var b : uint = 3;
    foo(a + b);
//CHK:    ^ type mismatch in expression
//CHK:    ^ expected an expression of type 'S', got 'vector<float,2>'

    // This used to get confused, with the `f` getting converted
    // to a `uint` before the addition.
    var u : uint2 = uint2(1, 2);
    var f : float = 3.0;
    foo(u + f);
//CHK:    ^ type mismatch in expression
//CHK:    ^ expected an expression of type 'S', got 'vector<float,2>'
}
