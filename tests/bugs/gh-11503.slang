// Regression coverage for shader-slang/slang#11503.
//
// The `IRTextureType` schema in hlsl.meta.slang declares the `format`
// operand as signed `int`; the synthesized constant must dump as `Int`,
// not `UInt`, to keep the IR-builder's hoistable-constant cache key
// aligned with sibling producers.

//TEST:SIMPLE(filecheck=IR): -target spirv-asm -entry computeMain -stage compute -dump-ir-after resolveTextureFormat

[format("r16f")]
param rwt2D : RWTexture2D<float>;

param outBuf : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : int = int(tid.x);
    rwt2D[uint2(uint(idx), uint(idx))] = float(idx);
    outBuf[idx] = float(idx);
}

// IR: ### AFTER resolveTextureFormat
// IR: TextureType({{.*}}, {{[0-9]+}} : Int){{.*}}= global_param
// IR-NOT: TextureType({{.*}}, {{[0-9]+}} : UInt){{.*}}= global_param
