// This test has been replaced by generated tests that cover all type pair
// combinations. See:
//   tests/generated/generics/gen-generic-type-promotion-inference.slang
//   tests/generated/generics/gen-generic-type-promotion-inference-64bit.slang
//
// To regenerate:
//   python3 extras/test-generators/generate-generic-type-promotion-tests.py
//
// This file retains a minimal smoke test for the basic case.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

func add<T : IArithmetic>(a : T, b : T) -> T
{
    return a + b;
}

func getInferredTypeCode<T : IArithmetic>(a : T, b : T) -> int
{
    if (T(-1) > T(0))
        return int(sizeof(T));
    else
        return -int(sizeof(T));
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // int8_t + int32_t: T = int32_t (signed, 4 bytes -> code -4)
    var a : int8_t = int8_t(3);
    var b : int32_t = 7;
    outputBuffer[0] = int(add(a, b));
    // CHECK: 10
    outputBuffer[1] = getInferredTypeCode(a, b);
    // CHECK: -4
}
