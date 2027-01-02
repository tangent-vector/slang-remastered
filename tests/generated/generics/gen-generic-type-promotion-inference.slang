// THIS IS A GENERATED FILE. DO NOT EDIT!
// Instead, edit extras/test-generators/generate-generic-type-promotion-tests.py
// and regenerate by running:
//
//     python3 extras/test-generators/generate-generic-type-promotion-tests.py
//
// Generic type promotion inference: core scalar types (8-32 bit)
// Tests 28 type pair combinations.
//
// Each case validates both the arithmetic result (add) and the inferred type
// identity (getInferredTypeCode). The type code encodes sizeof(T) with sign:
//   positive = unsigned type, negative = signed or float type.
//
// Bool pairs always join: against integer types the integer side is
// strictly better, and against floating-point types the one-off
// bool-loses tie-break applies, matching TryJoinTypes. Bool itself
// therefore never appears as an inferred type here.
//
// Excluded pairs: integer+half (E30081, CPU backend limitation),
// float+double (E30082 performance warning), and bool+floating or
// bool+pointer-sized-signed (E30081 for the `bool` operand).

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK): -output-using-type

func add<T : IArithmetic>(a : T, b : T) -> T
{
    return a + b;
}

// Returns a code identifying the inferred type T:
//   sizeof(T)  for unsigned types  (T(-1) > T(0))
//  -sizeof(T)  for signed / float types
func getInferredTypeCode<T : IArithmetic>(a : T, b : T) -> int
{
    if (T(-1) > T(0))
        return int(sizeof(T));
    else
        return -int(sizeof(T));
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var idx : int = 0;

    // Case 0: bool + int8_t -> T = int8_t (code -1)
    {
        var a : bool = true;
        var b : int8_t = int8_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -1
    }

    // Case 1: bool + int16_t -> T = int16_t (code -2)
    {
        var a : bool = true;
        var b : int16_t = int16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -2
    }

    // Case 2: bool + int32_t -> T = int32_t (code -4)
    {
        var a : bool = true;
        var b : int32_t = 7;
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 3: bool + uint8_t -> T = uint8_t (code 1)
    {
        var a : bool = true;
        var b : uint8_t = uint8_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 1
    }

    // Case 4: bool + uint16_t -> T = uint16_t (code 2)
    {
        var a : bool = true;
        var b : uint16_t = uint16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 2
    }

    // Case 5: bool + uint32_t -> T = uint32_t (code 4)
    {
        var a : bool = true;
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 8
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 6: int8_t + int16_t -> T = int16_t (code -2)
    {
        var a : int8_t = int8_t(3);
        var b : int16_t = int16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -2
    }

    // Case 7: int8_t + int32_t -> T = int32_t (code -4)
    {
        var a : int8_t = int8_t(3);
        var b : int32_t = 7;
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 8: int8_t + uint8_t -> T = uint8_t (code 1)
    {
        var a : int8_t = int8_t(3);
        var b : uint8_t = uint8_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 1
    }

    // Case 9: int8_t + uint16_t -> T = uint16_t (code 2)
    {
        var a : int8_t = int8_t(3);
        var b : uint16_t = uint16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 2
    }

    // Case 10: int8_t + uint32_t -> T = uint32_t (code 4)
    {
        var a : int8_t = int8_t(3);
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 11: int8_t + float -> T = float (code -4)
    {
        var a : int8_t = int8_t(3);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 12: int16_t + int32_t -> T = int32_t (code -4)
    {
        var a : int16_t = int16_t(3);
        var b : int32_t = 7;
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 13: int16_t + uint8_t -> T = int16_t (code -2)
    {
        var a : int16_t = int16_t(3);
        var b : uint8_t = uint8_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -2
    }

    // Case 14: int16_t + uint16_t -> T = uint16_t (code 2)
    {
        var a : int16_t = int16_t(3);
        var b : uint16_t = uint16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 2
    }

    // Case 15: int16_t + uint32_t -> T = uint32_t (code 4)
    {
        var a : int16_t = int16_t(3);
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 16: int16_t + float -> T = float (code -4)
    {
        var a : int16_t = int16_t(3);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 17: int32_t + uint8_t -> T = int32_t (code -4)
    {
        var a : int32_t = 3;
        var b : uint8_t = uint8_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 18: int32_t + uint16_t -> T = int32_t (code -4)
    {
        var a : int32_t = 3;
        var b : uint16_t = uint16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 19: int32_t + uint32_t -> T = uint32_t (code 4)
    {
        var a : int32_t = 3;
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 20: int32_t + float -> T = float (code -4)
    {
        var a : int32_t = 3;
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 21: uint8_t + uint16_t -> T = uint16_t (code 2)
    {
        var a : uint8_t = uint8_t(3);
        var b : uint16_t = uint16_t(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 2
    }

    // Case 22: uint8_t + uint32_t -> T = uint32_t (code 4)
    {
        var a : uint8_t = uint8_t(3);
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 23: uint8_t + float -> T = float (code -4)
    {
        var a : uint8_t = uint8_t(3);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 24: uint16_t + uint32_t -> T = uint32_t (code 4)
    {
        var a : uint16_t = uint16_t(3);
        var b : uint32_t = uint32_t(7u);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: 4
    }

    // Case 25: uint16_t + float -> T = float (code -4)
    {
        var a : uint16_t = uint16_t(3);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 26: uint32_t + float -> T = float (code -4)
    {
        var a : uint32_t = uint32_t(3u);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }

    // Case 27: half + float -> T = float (code -4)
    {
        var a : half = half(3);
        var b : float = float(7);
        outputBuffer[idx++] = int(add(a, b));
        // CHECK: 10
        outputBuffer[idx++] = getInferredTypeCode(a, b);
        // CHECK: -4
    }
}
