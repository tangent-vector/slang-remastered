// Load with a texel offset must read the same texel as Load at the offset coordinate (and the
// offset must matter: the neighbouring texel differs in the gradient texture).
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: Texture2D(size=8, content=gradient, mipMaps=1):name t2D
param t2D : Texture2D<float4>;
//TEST_INPUT: Texture2D(size=8, content=gradient, mipMaps=1, arrayLength=2):name t2DArray
param t2DArray : Texture2DArray<float4>;
//TEST_INPUT: Texture3D(size=8, content=gradient, mipMaps=1):name t3D
param t3D : Texture3D<float4>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var p : int2 = int2(3, 4);
    var same2D : bool = all(t2D.Load(int3(p, 0), int2(2, -1)) == t2D.Load(int3(p + int2(2, -1), 0)));
    var differs2D : bool = any(t2D.Load(int3(p, 0), int2(2, -1)) != t2D.Load(int3(p, 0)));
    var sameArray : bool = all(t2DArray.Load(int4(p, 1, 0), int2(-1, 1)) == t2DArray.Load(int4(p + int2(-1, 1), 1, 0)));
    var same3D : bool = all(t3D.Load(int4(p, 2, 0), int3(1, 0, -1)) == t3D.Load(int4(p + int2(1, 0), 1, 0)));

    // CHECK: 1
    // CHECK-NEXT: 1
    // CHECK-NEXT: 1
    // CHECK-NEXT: 1
    outputBuffer[0] = uint(same2D ? 1 : 0);
    outputBuffer[1] = uint(differs2D ? 1 : 0);
    outputBuffer[2] = uint(sameArray ? 1 : 0);
    outputBuffer[3] = uint(same3D ? 1 : 0);
}
