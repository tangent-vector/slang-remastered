//TEST:SIMPLE: -entry main -stage compute -no-codegen

interface IOrdinaryStage
{
    func invoke();
}

struct OrdinaryStage : IOrdinaryStage
{
    func invoke() {}
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var stage : OrdinaryStage;
    stage.invoke();
}
