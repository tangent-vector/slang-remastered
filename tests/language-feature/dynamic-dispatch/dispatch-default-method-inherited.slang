// Regression test for shader-slang/slang#11487 (the dynamic-dispatch variant of
// shader-slang/slang#12814).
//
// A default method declared on a *base* interface (`IShadingFunction.sample_eval`)
// dispatches to sibling `this` methods, and is called through an existential typed
// as a *derived* interface (`IBSDF : IShadingFunction`). The inherited default-impl
// witness entry on the nested base-interface witness table must be synthesized
// against that base table; otherwise the interior `this`-method lookups resolve to
// null and specialization asserts (slang-ir.cpp(9011)). Same producer root cause as
// #12814, reached through dynamic dispatch instead of static specialization.
//
// The `-cpu` compute run validates the arithmetic for both conformances (catching
// silent mis-resolution); the SPIR-V / HLSL / GLSL compile-only runs guard against
// a crash reintroduction on each backend called out in the original report.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SPV):-target spirv-asm -stage compute -entry computeMain

interface IShadingFunction
{
    func eval(wi : float, wo : float) -> float;
    func sample(wi : float) -> float;
    func pdf(wi : float, wo : float) -> float;

    // Default method on the BASE interface, dispatching to sibling `this` methods.
    func sample_eval(wi : float) -> float
    {
        var wo : float = sample(wi);
        return eval(wi, wo) / pdf(wi, wo);
    }
}

interface IBSDF : IShadingFunction
{
    func albedo(wi : float) -> float;
}

struct Lambert : IBSDF
{
    func eval(wi : float, wo : float) -> float { return wo; }
    func sample(wi : float) -> float { return wi; }
    func pdf(wi : float, wo : float) -> float { return 1.0; }
    func albedo(wi : float) -> float { return 0.5; }
}

struct Ggx : IBSDF
{
    func eval(wi : float, wo : float) -> float { return -wo; }
    func sample(wi : float) -> float { return -wi; }
    func pdf(wi : float, wo : float) -> float { return 2.0; }
    func albedo(wi : float) -> float { return 0.8; }
}

func makeBSDF(id : int) -> IBSDF
{
    if (id == 0)
        return Lambert();
    return Ggx();
}

// SPV: OpEntryPoint
// HLSL: void {{.*}}computeMain
// GLSL: void {{.*}}main

//TEST_INPUT: set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var lambert : IBSDF = makeBSDF(0);
    var ggx : IBSDF = makeBSDF(1);

    // Lambert: sample(1)=1, eval(1,1)=1, pdf(1,1)=1 -> sample_eval = 1.0.
    resultBuffer[0] = lambert.sample_eval(1.0);  // CHECK: 1.0
    // Lambert: albedo(1)=0.5.
    resultBuffer[1] = lambert.albedo(1.0);       // CHECK: 0.5
    // Ggx: sample(1)=-1, eval(1,-1)=1, pdf(1,-1)=2 -> sample_eval = 0.5.
    resultBuffer[2] = ggx.sample_eval(1.0);      // CHECK: 0.5
    // Ggx: albedo(1)=0.8.
    resultBuffer[3] = ggx.albedo(1.0);           // CHECK: 0.8
}
