// Negative regression tests for the builtin-operator fast path
// (`convertToBuiltinArithmeticOp`):
//   1. A user-defined `operator+` on a user struct must still be selected (the fast path is
//      gated on builtin scalar/vector/matrix operands and must not hijack user overloads).
//   2. `&&` must keep short-circuit semantics: the fast path bails on it (it is neither
//      arithmetic, comparison, nor bitwise) and `convertToLogicOperatorExpr` runs first, so the
//      right-hand side is not evaluated when the left is false.
//   3. A user-defined `operator|` with a builtin-float / user-type mix (`float | V`) must still be
//      selected: the float-bitwise rejection (#11648) fires only when BOTH operands are builtin, so
//      a builtin/user-type mix falls through to overload resolution.
//TEST:INTERPRET(filecheck=CHECK):

struct V
{
    var x : int;
}

// Sentinel multiplier (`* 1000`) makes a user-overload result distinguishable from any builtin add.
func +(a : V, b : int) -> V
{
    var r : V;
    r.x = a.x + b * 1000;
    return r;
}

// A user-defined `operator|` with a builtin-float / user-type mix. The float-bitwise fast-path
// rejection (#11648) only fires when BOTH operands are builtin, so this overload must still be
// selected for `float | V` rather than the operands being diagnosed as a float bitwise op.
func |(a : float, b : V) -> V
{
    var r : V;
    r.x = int(a) * 10 + b.x;
    return r;
}

func sideEffect() -> bool
{
    printf("called\n");
    return true;
}

func main()
{
    var v : V;
    v.x = 3;
    var r : V = v + 5; // must select the user operator+: 3 + 5*1000 = 5003
    printf("user=%d\n", r.x);
    //CHECK: user=5003

    var r2 : V = 2.0f | v; // must select user operator|(float, V): int(2.0)*10 + 3 = 23
    printf("userOr=%d\n", r2.x);
    //CHECK: userOr=23

    var b : bool = false && sideEffect(); // must short-circuit: sideEffect() not evaluated
    //CHECK-NOT: called
    printf("sc=%d\n", b ? 1 : 0);
    //CHECK: sc=0
}
