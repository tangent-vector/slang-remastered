// kernel-context-threading.slang

// This test tests out the slang-ir-explicit-global-context functionality for C++ like targets.
// In particular these require that the KernelContext is threaded through functions that access globals.
// Currently this is only really applicable to C++, but for completeness all targets are tested.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -xslang -matrix-layout-row-major

//TEST_INPUT:cbuffer(data=[1.0 0.0 0.0 0.0  0.0 1.0 0.0 0.0  0.0 0.0 1.0 0.0 10.0 20.0 30.0 1.0]):name matrixBuffer
param matrixBuffer : ConstantBuffer<float4x4>;

//TEST_INPUT:ubuffer(data=[0 0 0 0  0 0 0 0  0 0 0 0  0 0 0 0], stride=4):out,name rowOrderMatrixOutput
param rowOrderMatrixOutput : RWStructuredBuffer<float>;

func writeRow2(v : float4, rowIndex : int)
{
    var baseIndex : int = rowIndex * 4;

    rowOrderMatrixOutput[baseIndex + 0] = v.x;
    rowOrderMatrixOutput[baseIndex + 1] = v.y;
    rowOrderMatrixOutput[baseIndex + 2] = v.z;
    rowOrderMatrixOutput[baseIndex + 3] = v.w;
}

// Just to test threading works through multiple levels of functions.
func writeRow(v : float4, rowIndex : int)
{
    writeRow2(v, rowIndex);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : float4 = float4(1, 2, 3, 1);

    var M : float4x4 = matrixBuffer;

    var r : float4 = mul(v, M);

    writeRow(M[0], 0);
    writeRow(M[1], 1);
    writeRow(M[2], 2);
    writeRow(M[3], 3);
}
