//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: %[[PTR:[0-9a-zA-Z_]+]] = OpVectorShuffle %v2uint %{{.*}} %{{.*}} 0 1
// CHECK: %{{.*}} = OpUConvert %v2ushort %[[PTR]]

param tex : RWTexture2D<uint>;

func writeFlags(position : int2, flagsTexture : RWTexture2D<uint>, flags : uint)
{
    flagsTexture[position] = flags;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point main([SystemValue("DispatchThreadID")] threadId : uint3)
{
    var position : uint16_t2 = uint16_t2(threadId.xy);
    var flags : uint = 1;
    writeFlags(position, tex, flags);
}
