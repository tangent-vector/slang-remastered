// SM6.10 behavioral test for cooperative-vector reduce-sum accumulate.
// TODO: enable when GPU CI runners gain cs_6_10 / DXC SM6.10 support
//       (requires DXC >= v1.9.2609 and dx::linalg::VectorAccumulate in dx/linalg.h).
// Multi-threaded: 8 lanes each accumulate [1,1,1,1] into the same byte offset.
// Atomic reduce-sum yields output[i]=8; a non-atomic load/add/store loop would
// produce a smaller value due to lost updates under thread contention.
//TEST:SIMPLE(filecheck=DXIL):-target spirv -profile cs_6_10 -entry computeMain -Xdxc -Ibuild/dxc/include -Xdxc -Vd
//DXIL: result code = 0

// CHECK: type: half
// CHECK-NEXT: 8.0
// CHECK-NEXT: 8.0
// CHECK-NEXT: 8.0
// CHECK-NEXT: 8.0

//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=2):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<half>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=2),name=output
param output : RWByteAddressBuffer;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] groupIndex : uint)
{
    var vecA : CoopVec<half, 4>;
    for(var i : int = 0; i < vecA.getCount(); ++i)
        vecA[i] = half(1);

    coopVecReduceSumAccumulate(
        vecA,
        output,
        0,
    );

    AllMemoryBarrierWithGroupSync();

    if (groupIndex == 0)
    {
        for(var i : int = 0; i < vecA.getCount(); ++i)
            outputBuffer[i] = output.Load<half>(i * 2);
    }
}
