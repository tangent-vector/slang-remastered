// Verify that numeric-interface witnesses specialize to concrete target types and operations
// without retaining interface or witness artifacts.

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry computeMain -stage compute -experimental-feature
//TEST:SIMPLE(filecheck=EXTREMA-SPIRV): -target spirv-asm -entry extremaMain -stage compute -experimental-feature
//TEST:SIMPLE(filecheck=EXTREMA_SPIRV_NO_ARTIFACT): -target spirv-asm -entry extremaMain -stage compute -experimental-feature

// HLSL-NOT: __numericInterface
// HLSL-NOT: IElementaryFunctions
// HLSL-NOT: IReal
// HLSL: dot(
// HLSL-NOT: __numericsBuiltinDot
// HLSL-NOT: IDotProduct
// HLSL-NOT: __numericInterface
// HLSL-NOT: IElementaryFunctions
// HLSL-NOT: IReal
// HLSL: sin(
// HLSL-NOT: __numericInterface
// HLSL-NOT: IElementaryFunctions
// HLSL-NOT: IReal
// HLSL: exp(
// HLSL-NOT: __numericInterface
// HLSL-NOT: IElementaryFunctions
// HLSL-NOT: IReal

// SPIRV-NOT: __numericInterface
// SPIRV-NOT: IElementaryFunctions
// SPIRV-NOT: IReal

// Extrema calls made through the interface must specialize to native target operations. In
// particular, no witness or numerics-module adapter should survive specialization.
// EXTREMA-HLSL-COUNT-6: {{(min|max)}}(
// EXTREMA-GLSL-COUNT-6: {{(min|max)}}(

// Keep whole-output negative assertions in dedicated prefixes: when a negative directive shares a
// prefix with positive checks, FileCheck only applies it to the region before the next match.
// EXTREMA_HLSL_NO_ARTIFACT-NOT: INumericExtrema
// EXTREMA_HLSL_NO_ARTIFACT-NOT: __numericsBuiltin

// Native GLSL extrema calls need no NaN classification or selection expansion. These assertions
// cover the whole output so an added helper cannot hide outside the native-operation matches.
// EXTREMA_GLSL_NO_EXPANSION-NOT: isnan(
// EXTREMA_GLSL_NO_EXPANSION-NOT: mix(

// EXTREMA-SPIRV-DAG: %[[V3_INT:[A-Za-z0-9_]+]] = OpTypeVector %int 3
// EXTREMA-SPIRV-DAG: %[[V2_UINT:[A-Za-z0-9_]+]] = OpTypeVector %uint 2
// EXTREMA-SPIRV-DAG: OpExtInst %float {{.*}} NMin
// EXTREMA-SPIRV-DAG: OpExtInst %float {{.*}} NMax
// EXTREMA-SPIRV-DAG: OpExtInst %[[V3_INT]] {{.*}} SMin
// EXTREMA-SPIRV-DAG: OpExtInst %[[V3_INT]] {{.*}} SMax
// EXTREMA-SPIRV-DAG: OpExtInst %[[V2_UINT]] {{.*}} UMin
// EXTREMA-SPIRV-DAG: OpExtInst %[[V2_UINT]] {{.*}} UMax

// EXTREMA_SPIRV_NO_ARTIFACT-NOT: INumericExtrema
// EXTREMA_SPIRV_NO_ARTIFACT-NOT: __numericsBuiltin
// SPIRV: OpDot
// SPIRV-NOT: __numericsBuiltinDot
// SPIRV-NOT: IDotProduct
// SPIRV: OpExtInst {{.*}} Sin
// SPIRV-NOT: __numericInterface
// SPIRV-NOT: IElementaryFunctions
// SPIRV-NOT: IReal
// SPIRV: OpExtInst {{.*}} Exp
// SPIRV-NOT: __numericInterface
// SPIRV-NOT: IElementaryFunctions
// SPIRV-NOT: IReal

import slang.numerics;

param outputBuffer : RWStructuredBuffer<float4>;
param floatingInput : StructuredBuffer<float4>;
param integerInput : StructuredBuffer<int4>;
param unsignedInput : StructuredBuffer<uint4>;

func floatingCurve<T : IFloatingPoint & IReal>(x : T, y : T) -> T
{
    var elementary : T = sin(x) + exp(x) + sqrt(x) + powr(x, y);
    return min(elementary, max(divide(x, y), rcp(y)));
}

func integerCurve<T : IIntegerType>(x : T, y : T) -> T
{
    return (x / y + x % y) ^ (x | y);
}

func orderedMask<T : IComponentwiseOrdered>(x : T, y : T) -> T.Mask
{
    return x < y;
}

func reciprocal<T : IFractional>(value : T) -> T
{
    return rcp(value);
}

func dotProduct<T : IDotProduct>(left : T, right : T) -> T.Scalar
{
    return dot(left, right);
}

[ForceInline]
func interfaceMinimum<T : INumericExtrema>(left : T, right : T) -> T
{
    return min(left, right);
}

[ForceInline]
func interfaceMaximum<T : INumericExtrema>(left : T, right : T) -> T
{
    return max(left, right);
}

typealias RowMajorUInt2x2 = matrix<uint, 2, 2, MatrixLayoutMode.RowMajor>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var floatingResult : float4 = floatingCurve(floatingInput[0], floatingInput[1]);
    var matrixReciprocal : float2x2 = reciprocal(float2x2(2.0));
    var integerResult : int4 = integerCurve(integerInput[0], integerInput[1]);
    var ordered : bool = orderedMask(floatingInput[0], floatingInput[1]).all();
    var dotted : float = dotProduct(floatingInput[0], floatingInput[1]);
    outputBuffer[0] =
        floatingResult + float4(integerResult) + float(ordered) + matrixReciprocal[0][0] + dotted;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point extremaMain()
{
    var scalarMinimum : float = interfaceMinimum(floatingInput[0].x, floatingInput[1].x);
    var scalarMaximum : float = interfaceMaximum(floatingInput[0].y, floatingInput[1].y);

    var vectorMinimum : int3 = interfaceMinimum(integerInput[0].xyz, integerInput[1].xyz);
    var vectorMaximum : int3 = interfaceMaximum(integerInput[0].yzw, integerInput[1].yzw);

    var matrixLeft : RowMajorUInt2x2 = RowMajorUInt2x2(unsignedInput[0]);
    var matrixRight : RowMajorUInt2x2 = RowMajorUInt2x2(unsignedInput[1]);
    var matrixMinimum : RowMajorUInt2x2 = interfaceMinimum(matrixLeft, matrixRight);
    var matrixMaximum : RowMajorUInt2x2 = interfaceMaximum(matrixLeft, matrixRight);

    outputBuffer[0] = float4(scalarMinimum, scalarMaximum, vectorMinimum.xy);
    outputBuffer[1] = float4(vectorMinimum.z, vectorMaximum);
    outputBuffer[2] = float4(matrixMinimum[0], matrixMinimum[1]);
    outputBuffer[3] = float4(matrixMaximum[0], matrixMaximum[1]);
}
