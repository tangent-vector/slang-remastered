//TEST:INTERPRET(filecheck=CHECK):

// Two generic `where` constraints that share a leading associated-type access:
// `where T.A.B : ICnt where T.A.C : ICnt`. Checking the first drives the
// inheritance computation of `T.A`; the constraint scan must not force-resolve
// the second (still-unchecked) constraint, whose subject `T.A.C` would otherwise
// look up `C` on the in-progress `T.A` and spuriously report "member not found".
// This is the generic-parameter analogue of the interface-level case in
// tests/language-feature/interfaces/derived-interface-constraint-multiple-multilevel.slang;
// both scans share `tryResolveConstraintTypes`.

interface IVal
{
    func get() -> int;
}
interface ICnt
{
    func count() -> int;
}
interface IBC
{
    associatedtype B : IVal;
    associatedtype C : IVal;
    func getB() -> B;
    func getC() -> C;
}
interface IFoo
{
    associatedtype A : IBC;
    func getA() -> A;
}

struct VB : IVal, ICnt
{
    var n : int;
    func get() -> int { return n; }
    func count() -> int { return 100; }
}
struct VC : IVal, ICnt
{
    var n : int;
    func get() -> int { return n; }
    func count() -> int { return 200; }
}
struct BC : IBC
{
    typealias B = VB;
    typealias C = VC;
    func getB() -> VB { var v : VB; v.n = 3; return v; }
    func getC() -> VC { var v : VC; v.n = 7; return v; }
}
struct FooS : IFoo
{
    typealias A = BC;
    func getA() -> BC { var b : BC; return b; }
}

// Uses both `T.A.B : ICnt` and `T.A.C : ICnt` to call `count()`.
func sum<T : IFoo>(t : T) -> int where T.A.B : ICnt where T.A.C : ICnt
{
    return t.getA().getB().count() + t.getA().getC().count();
}

func main()
{
    var f : FooS;
    // 100 + 200 = 300.
    // CHECK: 300
    printf("%d\n", sum(f));
}
