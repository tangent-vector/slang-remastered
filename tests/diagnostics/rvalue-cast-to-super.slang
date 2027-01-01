//TEST:SIMPLE(filecheck=CHECK,exit-code=2):

interface IFoo
{
    func getVal() -> int;
    [mutating]
    func setVal(v : int);
}

interface IFooOuter : IFoo
{
}

struct StructForIFoo1 : IFooOuter
{
    init(v : int)
    {
        a = v;
    }
    var a : int = 0;
    func getVal() -> int
    {
        return a;
    }
    [mutating]
    func setVal(v : int)
    {
        a = v;
    }
}

func logic(v : inout IFoo)
{
    v = StructForIFoo1(1);
}
param buffer : RWStructuredBuffer<int>;

[shader("compute")]
entry_point computeMain()
{
    var data1 : IFooOuter;

    // CHECK: [E30047]: argument must be l-value
    // CHECK: rvalue-cast-to-super.slang:[[# @LINE+1]]:
    logic(data1);
}
