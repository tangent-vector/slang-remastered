//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: %{{.*}} = OpBitcast %v2uint %{{.*}}

param tex : RWTexture2D<uint3>;
func fn(origPos : inout int2, offset : uint)
{
  origPos.x += int(offset);
  origPos.y += int(offset);
}

func id(coord : float3) -> uint3
{
  return uint3(coord);
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point main([SystemValue("DispatchThreadID")] threadId : uint3)
{
    var index : uint3 = id(threadId);
    // Passing a uint3 swizzle as a parameter to a function expecting a int2 should result
    // in an explicit typecast from unsigned to signed
    fn(index.xy, 1);
    tex[threadId.xy] = index;
}