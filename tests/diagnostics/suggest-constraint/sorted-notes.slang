// Issue #13140: when several interfaces declare the missing member, the missing-constraint notes
// are emitted sorted by interface name, not in declaration or scope-walk order. `IZeta` is
// declared before `IAlpha`, and the notes still list `IAlpha` first.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

interface IZeta
{
    func ord() -> int;
}

interface IAlpha
{
    func ord() -> int;
}

func f<T>(t : T) -> int
{
    return t.ord();
}

// CHECK: error[E30027]: member not found
// CHECK: note[E30032]: consider adding a constraint such as 'where T : IAlpha'
// CHECK: note[E30032]: consider adding a constraint such as 'where T : IZeta'
