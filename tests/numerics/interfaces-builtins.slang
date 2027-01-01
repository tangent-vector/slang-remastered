// Verify that the public numeric interfaces support the same generic source shape for builtin
// scalars, vectors, and matrices. Keep these cases together so specialization cycles between
// distinct builtin conformances cannot hide behind single-instantiation tests.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3000: unrecognized identifier 'uint64_t'
//TEST:SIMPLE: -target spirv -entry main -stage compute -o numeric-interfaces-builtins.spv -experimental-feature

import slang.numerics;

param outputBuffer : RWStructuredBuffer<float>;

func splatValue<T : INumericShapedType>(value : T.Scalar) -> T
{
    return T.fromScalar(value);
}

func zeroValue<T : IAdditive>() -> T
{
    return T.zero();
}

func oneValue<T : INumeric>() -> T
{
    return T.one();
}

func fromBuiltinInteger<T : INumeric, TSource : IBuiltinScalarIntegerType>(value : TSource) -> T
{
    return T(value);
}

func fromBuiltinFloatingPoint<
    T : IFractional,
    TSource : IBuiltinScalarFloatingPointType>(value : TSource) -> T
{
    return T(value);
}

func addValues<T : IAdditive>(left : T, right : T) -> T
{
    return left + right;
}

func multiplyValues<T : INumeric>(left : T, right : T) -> T
{
    return left * right;
}

func integerQuotientAndRemainder<T : IIntegerType>(left : T, right : T) -> T
{
    return left / right + left % right;
}

func integerBitwise<T : IIntegerType>(left : T, right : T) -> T
{
    return (left & right) | (left ^ ~right);
}

func integerShift<T : IIntegerType>(value : T, left : T.ShiftAmount, right : T.ShiftAmount) -> T
{
    var value : T = value;
    value <<= left;
    return value >> right;
}

func signedIntegerValue<T : ISignedIntegerType>(value : T) -> T
{
    return -value;
}

func unsignedIntegerValue<T : IUnsignedIntegerType>(value : T) -> T
{
    return value;
}

func negateValue<T : ISignedNumeric>(value : T) -> T
{
    return -value;
}

func absoluteValue<T : ISignedNumeric>(value : T) -> T
{
    return abs(value);
}

func lessThanValues<T : IComponentwiseOrdered>(left : T, right : T) -> T.Mask
{
    return left < right;
}

func allEqual<T : IComponentwiseEquatable>(left : T, right : T) -> bool
{
    return all(left == right);
}

func fractionalCurve<T : IFractional>(value : T) -> T
{
    return abs(value) + rcp(value) + value * value + value / value + divide(value, value);
}

[require(cpp_cuda_glsl_hlsl_metal_spirv_llvm, sm_4_0_version)]
func floatingPointRounding<T : IFloatingPoint>(value : T) -> T
{
    return floor(value) + ceil(value) + round(value) + rint(value) + trunc(value);
}

func floatingPointFloorOnly<T : IFloatingPoint>(value : T) -> T
{
    return floor(value);
}

func floatingPointFractionalParts<T : IFloatingPoint>(value : T) -> T
{
    return frac(value) + fract(value);
}

func floatingPointBinaryRepresentationOperations<T : IFloatingPoint>(value : T, other : T) -> T
{
    return fmod(value, other) + copysign(value, other);
}

func floatingPointCompoundOperations<T : IFloatingPoint>(value : T, other : T) -> T
{
    var value : T = value;
    value += other;
    value -= other;
    value *= other;
    value /= other;
    value %= other;
    return value % other;
}

func floatingPointIncrementOperations<T : IFloatingPoint>(value : T) -> T
{
    var value : T = value;
    var result : T = +value;
    result += ++value;
    result += value++;
    result += --value;
    result += value--;
    return result;
}

func floatingPointSplit<T : IFloatingPoint>(value : T, integralPart : out T) -> T
{
    return modf(value, integralPart);
}

func floatingPointIsNaN<T : IFloatingPoint>(value : T) -> T.Mask
{
    return isnan(value);
}

func floatingPointIsFinite<T : IFloatingPoint>(value : T) -> T.Mask
{
    return isfinite(value);
}

func floatingPointIsInfinite<T : IFloatingPoint>(value : T) -> T.Mask
{
    return isinf(value);
}

func elementaryCurve<T : IFractional & IElementaryFunctions>(value : T) -> T
{
    var sineValue : T;
    var cosineValue : T;
    sincos(value, sineValue, cosineValue);

    return exp(value) + exp2(value) + exp10(value) + log(value) + log2(value) + log10(value) +
        sin(value * value) + cos(value) + tan(value) + asin(value) + acos(value) + atan(value) +
        atan2(value, value) + sinh(value) + cosh(value) + tanh(value) + asinh(value) +
        acosh(value + value + value) + atanh(value) + pow(value, value) + sqrt(value) +
        rsqrt(value) + powr(value, value) + sineValue + cosineValue;
}

func elementaryBase10Log<T : IExponentialFunctions>(value : T) -> T
{
    return log10(value);
}

func realMinimum<T : IReal>(left : T, right : T) -> T
{
    return min(left, right);
}

func realMaximum<T : IReal>(left : T, right : T) -> T
{
    return max(left, right);
}

func realThreeWayExtrema<T : IReal>(x : T, y : T, z : T) -> T
{
    return min3(x, y, z) + max3(x, y, z) + median3(x, y, z);
}

func realPositiveDifference<T : IReal>(x : T, y : T) -> T
{
    return fdim(x, y);
}

func floatingPointExtrema<T : IFloatingPoint & IReal>(x : T, y : T, z : T) -> T
{
    return fmin(x, y) + fmax(x, y) + fmin3(x, y, z) + fmax3(x, y, z) +
        fmedian3(x, y, z);
}

func realClamp<T : IReal>(value : T, minimumValue : T, maximumValue : T) -> T
{
    return clamp(value, minimumValue, maximumValue);
}

func realSaturate<T : IReal>(value : T) -> T
{
    return saturate(value);
}

func fractionalLerp<T : IFractional>(x : T, y : T, factor : T) -> T
{
    return lerp(x, y, factor);
}

func realSmoothstep<T : IReal>(minimumValue : T, maximumValue : T, value : T) -> T
{
    return smoothstep(minimumValue, maximumValue, value);
}

func realStep<T : IReal>(edge : T, value : T) -> T
{
    return step(edge, value);
}

func dotValues<T : IDotProduct>(left : T, right : T) -> T.Scalar
{
    return dot(left, right);
}

func sineVector<T, let N : int>(value : vector<T, N>) -> vector<T, N>
    where T : IBuiltinScalarFloatingPointType & ITrigonometricFunctions
{
    return sin(value);
}

func requireBuiltinScalarShapedType<T : IBuiltinScalarShapedType>() {}
func requireBuiltinScalarAdditive<T : IBuiltinScalarAdditive>() {}
func requireBuiltinScalarNumeric<T : IBuiltinScalarNumeric>() {}
func requireBuiltinScalarSignedNumeric<T : IBuiltinScalarSignedNumeric>() {}
func requireBuiltinScalarIntegerType<T : IBuiltinScalarIntegerType>() {}
func requireBuiltinScalarUnsignedIntegerType<T : IBuiltinScalarUnsignedIntegerType>() {}
func requireBuiltinScalarSignedIntegerType<T : IBuiltinScalarSignedIntegerType>() {}
func requireBuiltinScalarFractional<T : IBuiltinScalarFractional>() {}
func requireBuiltinScalarFloatingPointType<T : IBuiltinScalarFloatingPointType>() {}
func requireBuiltinScalarElementaryFunctions<T : IBuiltinScalarElementaryFunctions>() {}
func requireBuiltinScalarReal<T : IBuiltinScalarReal>() {}

func legacyArithmeticIdentity<T : IArithmetic>(value : T) -> T
{
    return value;
}

func legacyIntegerIdentity<T : IInteger>(value : T) -> T
{
    return value;
}

func legacyBuiltinFloatVector<T : __BuiltinFloatingPointType>(value : vector<T, 2>) -> vector<T, 2>
{
    return legacyArithmeticIdentity(value);
}

func legacyBuiltinFloatMatrix<T : __BuiltinFloatingPointType>(value : matrix<T, 2, 2>) -> matrix<T, 2, 2>
{
    return legacyArithmeticIdentity(value);
}

func legacyBuiltinIntegerVector<T : __BuiltinIntegerType>(value : vector<T, 2>) -> vector<T, 2>
{
    return legacyIntegerIdentity(value);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    requireBuiltinScalarShapedType<float>();
    requireBuiltinScalarAdditive<int>();
    requireBuiltinScalarNumeric<uint>();
    requireBuiltinScalarSignedNumeric<float>();
    requireBuiltinScalarIntegerType<int>();
    requireBuiltinScalarUnsignedIntegerType<uint>();
    requireBuiltinScalarSignedIntegerType<int>();
    requireBuiltinScalarFractional<float>();
    requireBuiltinScalarFloatingPointType<float>();
    requireBuiltinScalarElementaryFunctions<float>();
    requireBuiltinScalarReal<float>();

    var integerScalar : int = addValues(1, 2);
    var integerVector : int3 = multiplyValues(int3(1, 2, 3), int3(4, 5, 6));
    var signedIntegerVector : int3 = negateValue(integerVector);
    var absoluteIntegerVector : int3 = absoluteValue(signedIntegerVector);
    var integerDivision : int = integerQuotientAndRemainder(7, 3);
    var integerBits : uint3 = integerBitwise(uint3(1, 2, 3), uint3(3, 2, 1));
    var shiftedScalar : int = integerShift(7, 1, 1);
    var shiftedVector : int3 = integerShift(int3(7, 10, 12), int3(1, 2, 3), int3(0, 1, 2));
    var signedInteger : int = signedIntegerValue(1);
    var unsignedInteger : uint = unsignedIntegerValue(1u);

    var scalarOrder : bool = lessThanValues(1.0, 2.0);
    var vectorOrder : vector<bool, 3> = lessThanValues(float3(1.0), float3(2.0));
    var vectorEquality : bool = allEqual(float3(1.0), float3(1.0));

    var splatVector : float3 = splatValue<float3>(2.0);
    var zeroVector : int3 = zeroValue<int3>();
    var integerConstructedFromInt8 : int3 = fromBuiltinInteger<int3>(int8_t(3));
    var integerConstructedFromUInt : uint64_t = fromBuiltinInteger<uint64_t>(uint(4));
    var floatingMatrixConstructedFromHalf : float2x2 = fromBuiltinFloatingPoint<float2x2>(half(0.5));
    var floatingVectorConstructedFromDouble : float3 = fromBuiltinFloatingPoint<float3>(double(0.25));
    var oneMatrix : float2x2 = oneValue<float2x2>();
    var scalarFractional : float = fractionalCurve(2.0);
    var vectorFractional : float3 = fractionalCurve(float3(2.0));
    var matrixFractional : float2x2 = fractionalCurve(float2x2(2.0));

    var vectorRounding : float3 = floatingPointRounding(float3(1.5));
    var matrixFractionalParts : float2x2 = floatingPointFractionalParts(float2x2(1.5));
    var scalarBinaryRepresentation : float = floatingPointBinaryRepresentationOperations(1.5, -1.0);
    var vectorBinaryRepresentation : float3 = floatingPointBinaryRepresentationOperations(
        float3(1.5), float3(-1.0));
    var matrixBinaryRepresentation : float2x2 = floatingPointBinaryRepresentationOperations(
        float2x2(1.5), float2x2(-1.0));
    var scalarCompound : float = floatingPointCompoundOperations(1.5, 2.0);
    var vectorCompound : float3 = floatingPointCompoundOperations(float3(1.5), float3(2.0));
    var matrixCompound : float2x2 = floatingPointCompoundOperations(float2x2(1.5), float2x2(2.0));
    var scalarIncremented : float = floatingPointIncrementOperations(1.5);
    var vectorIncremented : float3 = floatingPointIncrementOperations(float3(1.5));
    var matrixIncremented : float2x2 = floatingPointIncrementOperations(float2x2(1.5));
    var scalarIntegralPart : float;
    var scalarSplitFractional : float = floatingPointSplit(1.5, scalarIntegralPart);
    var vectorIntegralPart : float3;
    var vectorSplitFractional : float3 = floatingPointSplit(float3(1.5), vectorIntegralPart);
    var matrixIntegralPart : float2x2;
    var matrixSplitFractional : float2x2 = floatingPointSplit(float2x2(1.5), matrixIntegralPart);
    var matrixNaN : matrix<bool, 2, 2> = floatingPointIsNaN(float2x2(1.5));
    var vectorFinite : vector<bool, 3> = floatingPointIsFinite(float3(1.5));
    var matrixInfinite : matrix<bool, 2, 2> = floatingPointIsInfinite(float2x2(1.0 / 0.0));
    var matrixElementary : float2x2 = elementaryCurve(float2x2(0.5));
    var scalarDotProduct : float = dotValues(2.0, 3.0);
    var vectorDotProduct : float = dotValues(float3(1.0, 2.0, 3.0), float3(4.0, 5.0, 6.0));
    var integerVectorDotProduct : int = dotValues(int3(1, 2, 3), int3(4, 5, 6));
    var publicBuiltinSine : float3 = sineVector(float3(0.5));

    var scalarMinimum : float = realMinimum(1.0, 2.0);
    var vectorMaximum : float3 = realMaximum(float3(1.0), float3(2.0));
    var scalarThreeWayExtrema : float = realThreeWayExtrema(1.0, 2.0, 3.0);
    var vectorThreeWayExtrema : float3 = realThreeWayExtrema(float3(1.0), float3(2.0), float3(3.0));
    var matrixThreeWayExtrema : float2x2 = realThreeWayExtrema(float2x2(1.0), float2x2(2.0), float2x2(3.0));
    var scalarPositiveDifference : float = realPositiveDifference(3.0, 1.0);
    var vectorPositiveDifference : float3 = realPositiveDifference(float3(3.0), float3(1.0));
    var matrixPositiveDifference : float2x2 = realPositiveDifference(float2x2(3.0), float2x2(1.0));
    var scalarFloatingPointExtrema : float = floatingPointExtrema(1.0, 2.0, 3.0);
    var vectorFloatingPointExtrema : float3 = floatingPointExtrema(float3(1.0), float3(2.0), float3(3.0));
    var matrixFloatingPointExtrema : float2x2 = floatingPointExtrema(float2x2(1.0), float2x2(2.0), float2x2(3.0));
    var scalarClamped : float = realClamp(2.0, 0.0, 1.0);
    var vectorSaturated : float3 = realSaturate(float3(0.5));
    var vectorInterpolated : float3 = fractionalLerp(float3(1.0), float3(3.0), float3(0.5));
    var vectorSmoothed : float3 = realSmoothstep(float3(0.0), float3(1.0), float3(0.5));
    var scalarStep : float = realStep(1.0, 0.5);
    var vectorStep : float3 = realStep(float3(0.0), float3(0.5));
    var legacyFloatVector : float2 = legacyBuiltinFloatVector(float2(1.0));
    var legacyFloatMatrix : float2x2 = legacyBuiltinFloatMatrix(float2x2(1.0));
    var legacyIntegerVector : int2 = legacyBuiltinIntegerVector(int2(1));

    var rowMajorLeft : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = 1.0;
    var rowMajorRight : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = 2.0;
    var rowMajorMinimum : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = realMinimum(rowMajorLeft, rowMajorRight);
    var rowMajorClamped : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = realClamp(rowMajorRight, rowMajorLeft, rowMajorRight);
    var rowMajorSmoothed : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = realSmoothstep(rowMajorLeft, rowMajorRight, rowMajorRight);
    var rowMajorStep : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = realStep(rowMajorRight, rowMajorLeft);
    var rowMajorNegative : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = -1.0;
    var rowMajorAbsolute : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = absoluteValue(rowMajorNegative);
    var rowMajorFinite : matrix<bool, 2, 2, MatrixLayoutMode.RowMajor> = floatingPointIsFinite(rowMajorLeft);
    var rowMajorRounding : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = floatingPointRounding(rowMajorLeft);
    var rowMajorFractionalParts : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = floatingPointFractionalParts(rowMajorLeft);
    var rowMajorBinaryRepresentation : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = floatingPointBinaryRepresentationOperations(rowMajorLeft, rowMajorRight);
    var rowMajorIntegralPart : matrix<float, 2, 2, MatrixLayoutMode.RowMajor>;
    var rowMajorSplitFractional : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = floatingPointSplit(rowMajorLeft, rowMajorIntegralPart);
    var rowMajorElementary : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = elementaryCurve(rowMajorLeft);

    outputBuffer[0] =
        float(integerScalar + signedIntegerVector.x + absoluteIntegerVector.x + integerDivision +
            int(integerBits.x) + shiftedScalar + shiftedVector.x + signedInteger +
            int(unsignedInteger)) +
        float(scalarOrder) + float(vectorOrder.x) + float(vectorEquality) + splatVector.x +
        float(zeroVector.x + integerConstructedFromInt8.x) +
        float(integerConstructedFromUInt) + floatingMatrixConstructedFromHalf[0][0] +
        floatingVectorConstructedFromDouble.x + oneMatrix[0][0] + scalarFractional +
        vectorFractional.x +
        matrixFractional[0][0] + vectorRounding.x + matrixFractionalParts[0][0] +
        scalarBinaryRepresentation + vectorBinaryRepresentation.x +
        matrixBinaryRepresentation[0][0] + scalarCompound + vectorCompound.x +
        matrixCompound[0][0] + scalarIncremented + vectorIncremented.x +
        matrixIncremented[0][0] + scalarIntegralPart + scalarSplitFractional +
        vectorIntegralPart.x + vectorSplitFractional.x + matrixIntegralPart[0][0] +
        matrixSplitFractional[0][0] + float(matrixNaN[0][0]) +
        float(vectorFinite.x) + float(matrixInfinite[0][0]) + matrixElementary[0][0] +
        scalarMinimum + vectorMaximum.x + scalarThreeWayExtrema + vectorThreeWayExtrema.x +
        matrixThreeWayExtrema[0][0] + scalarPositiveDifference + vectorPositiveDifference.x +
        matrixPositiveDifference[0][0] + scalarFloatingPointExtrema +
        vectorFloatingPointExtrema.x + matrixFloatingPointExtrema[0][0] + rowMajorMinimum[0][0] +
        rowMajorAbsolute[0][0] + float(rowMajorFinite[0][0]) + rowMajorRounding[0][0] +
        rowMajorFractionalParts[0][0] +
        rowMajorBinaryRepresentation[0][0] + rowMajorIntegralPart[0][0] +
        rowMajorSplitFractional[0][0] + rowMajorElementary[0][0] + scalarClamped +
        vectorSaturated.x + rowMajorClamped[0][0] + vectorInterpolated.x + vectorSmoothed.x +
        rowMajorSmoothed[0][0] + scalarStep + vectorStep.x + rowMajorStep[0][0] +
        legacyFloatVector.x + legacyFloatMatrix[0][0] + float(legacyIntegerVector.x) +
        scalarDotProduct + vectorDotProduct + float(integerVectorDotProduct) + publicBuiltinSine.x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point wgslMain()
{
    var value : float = 1.5;
    var matrixBase10Log : float2x2 = elementaryBase10Log(float2x2(value));
    outputBuffer[0] = floatingPointFloorOnly(value) + floatingPointFractionalParts(value) +
        float(floatingPointIsFinite(value)) + matrixBase10Log[0][0];
}
