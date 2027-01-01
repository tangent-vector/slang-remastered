//TEST:INTERPRET(filecheck=CHECK):

// Regression coverage for the ExtractExistentialType facet/witness re-rooting
// (#11464). Opening an existential of a *derived* interface (`IDerived`) and
// dispatching a requirement *inherited* from its base (`IBase`) exercises the
// re-rooting: the opened existential's inherited base facet must carry a witness
// rooted at the opened value, not at the interface's `This`. A non-canonical or
// mis-rooted inherited facet would mis-dispatch (or fail to intern) here.

interface IBase
{
    associatedtype D : IBase;
    func baseVal() -> int;
}

interface IDerived : IBase
{
    func derivedVal() -> int;
}

struct C : IDerived
{
    typealias D = C;
    func baseVal() -> int { return 40; }
    func derivedVal() -> int { return 2; }
}

// `obj` is an opened `IDerived` existential; `baseVal()` is the inherited `IBase`
// requirement dispatched through the re-rooted inherited facet.
func sumThroughExistential(obj : IDerived) -> int
{
    return obj.baseVal() + obj.derivedVal();
}

func main()
{
    var c : C;
    // CHECK: 42
    printf("%d\n", sumThroughExistential(c));
}
