//TEST:SIMPLE(filecheck=CHECK): -stage fragment -entry main -target spirv
//TEST:SIMPLE(filecheck=CHECK): -stage fragment -entry main -target spirv

// CHECK: OpImageDrefGather
// CHECK: OpImageDrefGather
// CHECK: OpImageDrefGather
// CHECK: OpImageDrefGather

param t : Texture2D;
param s : SamplerState;
param sc : SamplerComparisonState;
[shader("fragment")]
entry_point main(result : out float4)
{
    let loc : float2 = float2(1,2);
    let cmp : float = 3;
    let off : int2 = int2(4,5);
    { result = t.GatherCmp(sc, loc, cmp)
         + t.GatherCmp(sc, loc, cmp, off)
         + t.GatherCmp(sc, loc, cmp, off, off, off, off)
         + t.GatherCmpRed(sc, loc, cmp, int2(6,6), int2(7,7), int2(8,8), int2(9,9)); return; }
}
