//TEST:SIMPLE: -experimental-feature -no-codegen

import slang.raytracing.portable;

interface IClosestHitShader
{
    func invoke();
}

interface ITraceProgramSchema {}

struct OrdinaryStage : IClosestHitShader
{
    func invoke() {}
}

struct OrdinarySchema : ITraceProgramSchema {}

func useOrdinaryTypes(stage : OrdinaryStage, schema : OrdinarySchema)
{
    stage.invoke();
    OrdinaryStage();
    OrdinarySchema();
}
