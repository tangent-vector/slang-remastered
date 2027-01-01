//TEST:SIMPLE(filecheck=SPIRV): -entry main -stage compute -target spirv
//TEST:SIMPLE(filecheck=SPIRV): -entry main -stage compute -target spirv
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'QuadReadLaneAt'

param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var x : float = output[0];
    var vx : float3 = float3(x, x, x);

    var v1 : float = QuadReadLaneAt(x, 1);
    var v11 : float = QuadReadLaneAt(vx, 1).x;
    var v2 : float = QuadReadAcrossX(x);
    var v21 : float = QuadReadAcrossX(vx).x;
    var v3 : float = QuadReadAcrossY(x);
    var v31 : float = QuadReadAcrossY(vx).x;
    var v4 : float = QuadReadAcrossDiagonal(x);
    var v41 : float = QuadReadAcrossDiagonal(vx).x;

    output[0] = v1 + v2 + v3 + v4 + v11 + v21 + v31 + v41;

    // HLSL: QuadReadLaneAt
    // HLSL: QuadReadLaneAt
    // HLSL: QuadReadAcrossX
    // HLSL: QuadReadAcrossX
    // HLSL: QuadReadAcrossY
    // HLSL: QuadReadAcrossY
    // HLSL: QuadReadAcrossDiagonal
    // HLSL: QuadReadAcrossDiagonal

    // SPIRV: OpGroupNonUniformQuadBroadcast {{.*}} %{{u?int_3}} {{.*}} %{{u?int_1}}
    // SPIRV: OpGroupNonUniformQuadBroadcast {{.*}} %{{u?int_3}} {{.*}} %{{u?int_1}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_0}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_0}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_1}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_1}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_2}}
    // SPIRV: OpGroupNonUniformQuadSwap {{.*}} %{{u?int_3}} {{.*}} %{{u?int_2}}

    // METAL: quad_shuffle
    // METAL: quad_shuffle
    // METAL: ^ 1
    // METAL: quad_shuffle
    // METAL: quad_shuffle
    // METAL: ^ 2
    // METAL: quad_shuffle
    // METAL: quad_shuffle
    // METAL: ^ 3
    // METAL: quad_shuffle
    // METAL: quad_shuffle

    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, (_getLaneId() & 0xFFFFFFFC) | ((1U) & 3))
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, (_getLaneId() & 0xFFFFFFFC) | ((1U) & 3))
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 1)
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 1)
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 2)
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 2)
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 3)
    // CUDA: _waveShuffleMultiple({{.*}}, {{.*}}, _getLaneId() ^ 3)
}
