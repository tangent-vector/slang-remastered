// The unary `+` operator is an identity operator and must be folded like other unary operators.
// Previously, it was implemented as a hand-written `operator+` without an intrinsic operator.
// Now that constant folding can handle this operator, an expression remains constant even if it
// contains a single `+` within a const-expr.
//TEST:INTERPRET(filecheck=CHECK):

@Compile let kCount : int = 3;
@Compile let kNegated : int = -+kCount;
@Compile let kUnsigned : uint = +7u;

func main()
{
    var a : int[+kCount];
    var b : uint[kUnsigned + 2u];
    //CHECK: 3 -3 9
    printf("%d %d %d\n", a.getCount(), kNegated, b.getCount());

    // Unary `+` on vectors and matrices is generated from the same table entry as the scalar
    // form, so it must likewise leave its operand untouched.
    var v : float3 = +float3(1, 2, 3);
    var m : float2x2 = +float2x2(4, 5, 6, 7);
    var iv : int3 = +int3(8, 9, 10);
    //CHECK: 1 2 3 4 7 8 10
    printf(
        "%d %d %d %d %d %d %d\n",
        int(v.x),
        int(v.y),
        int(v.z),
        int(m[0][0]),
        int(m[1][1]),
        iv.x,
        iv.z);
}
