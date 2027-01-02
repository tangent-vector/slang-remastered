// The mixed-type fast path (`unifyBaseType` / `coerceOperandsOfBuiltinBinaryExpr`) must select
// the SAME common operand type that generic `operator OP` overload resolution would. Slang's
// usual-arithmetic-conversions pick the float operand even when it is *smaller* than the int
// operand, because `int -> half` costs less than `int -> float` plus `half -> float`; so
// `int + half` resolves to `half`, not `float`. (Verified: disabling the fast path produces the
// identical selections.) This pins that the hard-coded promotion table does not diverge.
//TEST:INTERPRET(filecheck=CHECK):

func which(v : half) -> int
{
    return 1;
}
func which(v : float) -> int
{
    return 2;
}
func which(v : double) -> int
{
    return 3;
}

func main()
{
    var i : int = 5;
    var h : half = 2.0h;
    var i64 : int64_t = 5;
    var u : uint = 3u;
    printf("%d\n", which(half(i) + h)); // int   + half -> half
    //CHECK: 1
    printf("%d\n", which(half(i64) + h)); // int64 + half -> half
    //CHECK: 1
    printf("%d\n", which(half(u) + h)); // uint  + half -> half
    //CHECK: 1
    printf("%d\n", which(float(i) + 1.0f)); // int   + float -> float
    //CHECK: 2
}
