//TEST:SIMPLE(diag=CHECK): -target spirv -entry hullMain -stage hull -entry constants -stage hull -O0 -validate-ir

// `constants` is both an entry point and the patch-constant function for `hullMain`.
// Resource-global legalization can create and initialize a local for its normal entry-point
// invocation. `IRPatchConstantFuncDecoration` causes an additional invocation without an `IRCall`
// argument list that the pass can extend.

param texture : Texture2D<float4>;
@Strand var cachedTexture : Texture2D<float4> = texture;

struct HullOutput
{
    var position : float2;
}

struct PatchOutput
{
    [SystemValue("TessFactor")] var edgeFactors : float[4];
    [SystemValue("InsideTessFactor")] var insideFactors : float[2];
    var value : uint;
}

[shader("hull")]
[domain("quad")]
[partitioning("integer")]
[outputtopology("triangle_ccw")]
[outputcontrolpoints(4)]
[patchconstantfunc("constants")]
entry_point hullMain(entryPointResult : out HullOutput)
{
    var result : HullOutput;
    result.position = float2(1);
    { entryPointResult = result; return; }
}

[shader("hull")]
entry_point constants(entryPointResult : out PatchOutput)
//CHECK:    ^^^^^^^^^ entry point may be invoked through a path that cannot receive mutable resource state
//CHECK:    ^^^^^^^^^ entry point 'constants' accesses mutable resource state and may be invoked through another path for which Slang cannot add generated resource arguments; move the shared implementation to an ordinary function and pass the resource explicitly
{
    var result : PatchOutput;
    result.edgeFactors[0] = 1;
    result.edgeFactors[1] = 2;
    result.edgeFactors[2] = 3;
    result.edgeFactors[3] = 4;
    result.insideFactors[0] = 0.5;
    result.insideFactors[1] = 0.5;
    result.value = uint(cachedTexture.Load(int3(0, 0, 0)).x);
    { entryPointResult = result; return; }
}
