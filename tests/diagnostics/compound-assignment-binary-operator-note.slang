//TEST:SIMPLE(filecheck=CHECK,exit-code=2):-target spirv

// Issue #14038: Slang does not derive `x op= y` from `operator op`. When no `operator op=`
// applies but `x = x op y` would type-check, the E39999 error gets a note (E40026) that says to
// declare `operator op=` with an `inout` first parameter, or to write `x = x op y`. When the
// binary operator does not apply either, or its result does not convert back to the type of
// `x`, there is no note.

// The repro from the issue.
struct S3
{
    var a : float; var b : float; var c : float;
}
func -(x : S3, y : S3) -> S3 { return S3(x.a - y.a, x.b - y.b, x.c - y.c); }
func *(x : S3, s : float) -> S3 { return S3(x.a * s, x.b * s, x.c * s); }

func subtractS3(x : inout S3, y : S3)
{
    x -= y;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (S3, S3)
// CHECK: note[E40026]: '-' applies to these arguments, but '-=' is not derived from it: declare 'operator-=' with an 'inout' first parameter, or write 'x = x - y'

// The right operand has a different type from the left one. Here the builtin scalar `*=` is the
// one closest candidate, so the error is its type mismatch rather than E39999; the note is the
// same.
func scale(x : inout S3, s : float)
{
    x *= s;
}
// CHECK: error[E30019]: type mismatch in expression
// CHECK: note[E40026]: '*' applies to these arguments, but '*=' is not derived from it: declare 'operator*=' with an 'inout' first parameter, or write 'x = x * y'

// Bitwise and shift compound operators.
struct Flags
{
    var bits : uint;
}
func |(x : Flags, y : Flags) -> Flags { return Flags(x.bits | y.bits); }
func <<(x : Flags, n : int) -> Flags { return Flags(x.bits << uint(n)); }

func setFlags(f : inout Flags, g : Flags)
{
    f |= g;
    f <<= 2;
}
// CHECK: error[E39999]: no overload for '|=' applicable to arguments of type (Flags, Flags)
// CHECK: note[E40026]: '|' applies to these arguments, but '|=' is not derived from it: declare 'operator|=' with an 'inout' first parameter, or write 'x = x | y'
// CHECK: error[E39999]: no overload for '<<=' applicable to arguments of type (Flags, int)
// CHECK: note[E40026]: '<<' applies to these arguments, but '<<=' is not derived from it: declare 'operator<<=' with an 'inout' first parameter, or write 'x = x << y'

// No note when the binary operator does not apply: `S3` has no `operator+` and no `operator/`.
func addAndDivide(x : inout S3, y : S3)
{
    x += y;
    x /= y;
}
// CHECK: error[E39999]: no overload for '+=' applicable to arguments of type (S3, S3)
// CHECK-NOT: E40026
// CHECK: error[E39999]: no overload for '/=' applicable to arguments of type (S3, S3)
// CHECK-NOT: E40026

// No note when the binary operator applies but its result is not the left operand's type, so
// `x = x ^ y` would not compile either.
struct Mask
{
    var bits : uint;
}
func ^(x : Mask, y : Mask) -> S3 { return S3(0, 0, 0); }

func toggle(m : inout Mask, n : Mask)
{
    m ^= n;
}
// CHECK: error[E39999]: no overload for '^=' applicable to arguments of type (Mask, Mask)
// CHECK-NOT: E40026

// No note when the left operand is not assignable: `x = x - y` would not compile either.
func makeS3() -> S3 { return S3(0, 0, 0); }

func subtractFromTemporary(y : S3)
{
    makeS3() -= y;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (S3, S3)
// CHECK-NOT: E40026

// No note when the right operand cannot be passed to the binary operator's `inout` or `out`
// parameter: `x = x & makeS3()` and `x = x | makeS3()` would not compile either.
func &(x : S3, y : inout S3) -> S3 { return x; }
func |(x : S3, y : out S3) -> S3 { y = x; return x; }

func combineWithTemporary(x : inout S3)
{
    x &= makeS3();
    x |= makeS3();
}
// CHECK: error[E39999]: no overload for '&=' applicable to arguments of type (S3, S3)
// CHECK-NOT: E40026
// CHECK: error[E39999]: no overload for '|=' applicable to arguments of type (S3, S3)
// CHECK-NOT: E40026

// Generics: the note follows overload resolution of the binary operator, including generic
// operators and their constraints.
interface ISubtractable
{
    func subtract(other : This) -> This;
}
func -<T : ISubtractable>(x : T, y : T) -> T { return x.subtract(y); }

struct Vec2 : ISubtractable
{
    var x : float; var y : float;
    func subtract(other : Vec2) -> Vec2 { return Vec2(x - other.x, y - other.y); }
}

// A concrete type that meets the generic operator's constraint gets the note.
func subtractVec2(a : inout Vec2, b : Vec2)
{
    a -= b;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (Vec2, Vec2)
// CHECK: note[E40026]: '-' applies to these arguments, but '-=' is not derived from it

// So does a type parameter that meets it.
func subtractGeneric<T : ISubtractable>(a : inout T, b : T)
{
    a -= b;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (T, T)
// CHECK: note[E40026]: '-' applies to these arguments, but '-=' is not derived from it

// A type that does not meet the constraint gets no note.
struct NotSubtractable
{
    var x : float;
}

func subtractUnconstrained(a : inout NotSubtractable, b : NotSubtractable)
{
    a -= b;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (NotSubtractable, NotSubtractable)
// CHECK-NOT: E40026

// An unconstrained type parameter gets no note.
func subtractAny<T>(a : inout T, b : T)
{
    a -= b;
}
// CHECK: error[E39999]: no overload for '-=' applicable to arguments of type (T, T)
// CHECK-NOT: E40026
