//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -experimental-feature
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3000: unrecognized identifier 'uint16_t'
//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -o builtin-scalar-numeric-extrema.spv -experimental-feature

// Verify that builtin scalar numeric constraints include extrema operations across signed-integer,
// unsigned-integer, and floating-point domains.

// CHECK: type: int32_t
// CHECK-NEXT: 10
// CHECK-NEXT: 20
// CHECK-NEXT: 2
// CHECK-NEXT: 7
// CHECK-NEXT: 12
// CHECK-NEXT: 10
// CHECK-NEXT: 20
// CHECK-NEXT: 7
// CHECK-NEXT: 8

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer

import slang.numerics;

param outputBuffer : RWStructuredBuffer<int>;

func boundedProductSum<T : IBuiltinScalarNumeric>(left : T, right : T, upperBound : T) -> T
{
    var result : T = left * right + left;
    var bounded : T = min(max(result, T.zero()), upperBound);
    return clamp(bounded, T.zero(), upperBound);
}

func boundedVectorProductSum<T : IBuiltinScalarNumeric, let N : int>(
    left : vector<T, N>,
    right : vector<T, N>,
    upperBound : vector<T, N>) -> vector<T, N>
{
    var result : vector<T, N>;
    for (var index : int = 0; index < N; ++index)
        result[index] = boundedProductSum(left[index], right[index], upperBound[index]);
    return result;
}

func requireBuiltinScalarNumeric<T : IBuiltinScalarNumeric>()
{}

func requireNumericExtrema<T : INumericExtrema>()
{}

func proveBuiltinScalarSignedNumericRefinement<T : IBuiltinScalarSignedNumeric>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarIntegerTypeRefinement<T : IBuiltinScalarIntegerType>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarUnsignedIntegerTypeRefinement<T : IBuiltinScalarUnsignedIntegerType>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarSignedIntegerTypeRefinement<T : IBuiltinScalarSignedIntegerType>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarFractionalRefinement<T : IBuiltinScalarFractional>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarFloatingPointTypeRefinement<T : IBuiltinScalarFloatingPointType>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

func proveBuiltinScalarRealRefinement<T : IBuiltinScalarReal>()
{
    requireBuiltinScalarNumeric<T>();
    requireNumericExtrema<T>();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Compile the complete intended builtin scalar domain. The operation-bearing cases below
    // exercise one representative from each major numeric family.
    requireBuiltinScalarNumeric<int8_t>();
    requireBuiltinScalarNumeric<int16_t>();
    requireBuiltinScalarNumeric<int>();
    requireBuiltinScalarNumeric<int64_t>();
    requireBuiltinScalarNumeric<intptr_t>();
    requireBuiltinScalarNumeric<uint8_t>();
    requireBuiltinScalarNumeric<uint16_t>();
    requireBuiltinScalarNumeric<uint>();
    requireBuiltinScalarNumeric<uint64_t>();
    requireBuiltinScalarNumeric<uintptr_t>();
    requireBuiltinScalarNumeric<half>();
    requireBuiltinScalarNumeric<float>();
    requireBuiltinScalarNumeric<double>();

    proveBuiltinScalarSignedNumericRefinement<float>();
    proveBuiltinScalarIntegerTypeRefinement<int>();
    proveBuiltinScalarUnsignedIntegerTypeRefinement<uint>();
    proveBuiltinScalarSignedIntegerTypeRefinement<int>();
    proveBuiltinScalarFractionalRefinement<float>();
    proveBuiltinScalarFloatingPointTypeRefinement<float>();
    proveBuiltinScalarRealRefinement<float>();

    outputBuffer[0] = boundedProductSum(3, 4, 10);
    outputBuffer[1] = int(boundedProductSum(5u, 6u, 20u));
    outputBuffer[2] = int(boundedProductSum(0.75f, 4.0f, 2.5f));

    var vectorResult : int2 = boundedVectorProductSum(int2(2, 5), int2(4, 3), int2(7, 12));
    outputBuffer[3] = vectorResult.x;
    outputBuffer[4] = vectorResult.y;

    // These calls also verify that the C++ and CUDA preludes provide the helper names emitted for
    // extrema over the small builtin integer types.
    outputBuffer[5] = int(boundedProductSum(int8_t(3), int8_t(4), int8_t(10)));
    outputBuffer[6] = int(boundedProductSum(int16_t(5), int16_t(6), int16_t(20)));
    outputBuffer[7] = int(boundedProductSum(uint8_t(4), uint8_t(2), uint8_t(7)));
    outputBuffer[8] = int(boundedProductSum(uint16_t(2), uint16_t(3), uint16_t(12)));
}
