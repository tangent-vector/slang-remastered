//TEST:SIMPLE(diag=CHECK,exit-code=0):

// Test that passing the same variable to multiple out/inout parameters
// produces a warning about potential aliasing (issue #10699).

func addConsumeTwoValues(
    i1 : inout int, i2 : inout int, o : inout int)
{
    o += i1;
    i1 = -1;
    o += i2;
    i2 = -1;
}

func twoOut(a : out int, b : out int)
{
    a = 1;
    b = 2;
}

func inAndInout(a : int, b : inout int)
{
    b += a;
}

func twoRef(a : ref int, b : ref int)
{
    var t : int = a; a = b; b = t;
}

struct S { var x : int; var y : int; }

func twoInoutInt(a : inout int, b : inout int)
{
    a += b; b -= a;
}

func twoInoutUint(a : inout uint, b : inout uint)
{
    a += b; b -= a;
}

func readBoth(a : int, b : int) {}

// Regression for #11878 review: inside a method an unqualified member `x` is
// `MemberExpr(base=ThisExpr, decl=x)`. The aliasing check must still diagnose
// `twoInoutInt(x, x)` (this.x aliasing itself) via the ThisExpr base case,
// while not flagging `this.x` against a different object's field.
struct WithMethods
{
    var x : int;

    [mutating]
    func selfAlias()
    {
        // Implicit this.x passed to both inout params: expect the aliasing warning.
        twoInoutInt(x, x);
//CHECK:            ^ potentially aliased argument to a parameter that may be written
//CHECK:            ^ passing the same value to both may produce undefined behavior
    }

    [mutating]
    func otherObject(other : inout WithMethods)
    {
        // this.x vs other.x are different objects, so no warning is expected;
        // exhaustive mode fails the test if a spurious diagnostic is emitted.
        twoInoutInt(this.x, other.x);
    }
}

struct BoundingBox { var minBounds : int4; }

param boundingBoxes : RWStructuredBuffer<BoundingBox>;

// Regression for #11878: the same field of two *different* objects must not
// be reported as aliasing. Before the fix, MemberExpr (which derives from
// DeclRefExpr) was caught by the bare-DeclRefExpr case, which compared only
// the field declaration and ignored the base object, so `dest.minBounds[0]`
// and `bbox.minBounds[0]` were wrongly flagged.
func expandBoundingBox(index : uint, bbox : BoundingBox)
{
    var unused : int;
    // NOTE: no aliasing warning expected here. This test runs in exhaustive
    // mode, so any unannotated diagnostic (e.g. a spurious E30051) fails it.
    InterlockedMin(boundingBoxes[index].minBounds[0], bbox.minBounds[0], unused);
}

struct WithStatic { static @Strand var counter : int; }

// Regression for #11878: a static member is a StaticMemberExpr, which derives
// from DeclRefExpr but is not a MemberExpr, so it goes through the bare-DeclRef
// branch (guarded by `!as<MemberExpr>(b)`). Passing the same static to both
// inout params refers to the same storage and must still be flagged.
func staticMemberAlias()
{
    twoInoutInt(WithStatic.counter, WithStatic.counter);
//CHECK:                   ^^^^^^^ potentially aliased argument to a parameter that may be written
//CHECK:                   ^^^^^^^ argument for 'inout' parameter 'a' may alias argument for 'inout' parameter 'b'; passing the same value to both may produce undefined behavior
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var a : int = 0;
    var b : int = 1;

    // Positive: same variable to two inout params.
    addConsumeTwoValues(a, b, a);
//CHECK:                ^ potentially aliased argument to a parameter that may be written
//CHECK:                ^ argument for 'inout' parameter 'i1' may alias argument for 'inout' parameter 'o'; passing the same value to both may produce undefined behavior

    // Positive: same variable to two out params.
    twoOut(a, a);
//CHECK:   ^ potentially aliased argument to a parameter that may be written
//CHECK:   ^ argument for 'out' parameter 'a' may alias argument for 'out' parameter 'b'; passing the same value to both may produce undefined behavior

    // Negative: same variable to in and inout params — no warning expected,
    // because the `in` parameter is a copy taken before the call.
    inAndInout(a, a);

    // Negative: same variable to two ref params — no warning expected, because a
    // function with two reference parameters has opted into reference semantics.
    twoRef(a, a);

    // Positive: identical struct field to two inout params.
    var s : S;
    twoInoutInt(s.x, s.x);
//CHECK:          ^ potentially aliased argument to a parameter that may be written
//CHECK:          ^ passing the same value to both may produce undefined behavior

    // Positive: identical array element to two inout params.
    var arr : int[4];
    twoInoutInt(arr[0], arr[0]);
//CHECK:           ^ potentially aliased argument to a parameter that may be written
//CHECK:           ^ passing the same value to both may produce undefined behavior

    // Positive: coerced inout argument (exercises TypeCastExpr peeling).
    twoInoutUint(a, a);
//CHECK:         ^ potentially aliased argument to a parameter that may be written
//CHECK:         ^ passing the same value to both may produce undefined behavior

    // Negative: distinct variables — no warning expected.
    twoOut(a, b);
//CHECK-NOT: potentially aliased

    // Negative: two in params — no warning expected.
    readBoth(a, a);
//CHECK-NOT: potentially aliased

    // Negative: distinct struct fields — no warning expected.
    twoInoutInt(s.x, s.y);
//CHECK-NOT: potentially aliased

    // Negative: same field of two *different* struct objects — no warning
    // expected (regression for #11878). Exhaustive mode fails the test if a
    // spurious warning is emitted here.
    var s2 : S;
    twoInoutInt(s.x, s2.x);

    // Negative: distinct array elements — no warning expected.
    twoInoutInt(arr[0], arr[1]);
//CHECK-NOT: potentially aliased

    // Negative: compound assignment operator (a += a is well-defined).
    a += a;
//CHECK-NOT: potentially aliased
}
