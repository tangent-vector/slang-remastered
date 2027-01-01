//TEST:COMPARE_COMPUTE(targets=all):

// Test that min/max can be used with IArithmetic constraint (issue #9395)
// This verifies that generic code can use min/max for both integer and float types.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Custom type conforming to IArithmetic to test the lessThan fallback path
struct MyNumber : IArithmetic
{
    var value : int;

    // IComparable requirements
    func equals(other : This) -> bool { return value == other.value; }
    func lessThan(other : This) -> bool { return value < other.value; }
    func lessThanOrEquals(other : This) -> bool { return value <= other.value; }

    // IArithmetic requirements
    func add(other : This) -> This { var r : MyNumber; r.value = value + other.value; return r; }
    func sub(other : This) -> This { var r : MyNumber; r.value = value - other.value; return r; }
    func mul(other : This) -> This { var r : MyNumber; r.value = value * other.value; return r; }
    func div(other : This) -> This { var r : MyNumber; r.value = value / other.value; return r; }
    func mod(other : This) -> This { var r : MyNumber; r.value = value % other.value; return r; }
    func neg() -> This { var r : MyNumber; r.value = -value; return r; }

    init(val : int) { value = val; }
    init(other : This) { value = other.value; }
}

// Generic min function using IArithmetic constraint (works for both int and float)
func genericMinArithmetic<T : IArithmetic>(a : T, b : T) -> T
{
    return min(a, b);
}

// Generic max function using IArithmetic constraint (works for both int and float)
func genericMaxArithmetic<T : IArithmetic>(a : T, b : T) -> T
{
    return max(a, b);
}

// Generic min function using IInteger constraint (integer-specific)
func genericMinInteger<T : IInteger>(a : T, b : T) -> T
{
    return min(a, b);
}

// Generic max function using IFloat constraint (float-specific)
func genericMaxFloat<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

// Generic function that uses both min and max
func genericClamp<T : IArithmetic>(val : T, minVal : T, maxVal : T) -> T
{
    return min(max(val, minVal), maxVal);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Test IArithmetic constraint with integers
    var intA : int = 5;
    var intB : int = 3;

    var intMin : int = genericMinArithmetic<int>(intA, intB);  // Expected: 3
    var intMax : int = genericMaxArithmetic<int>(intA, intB);  // Expected: 5
    var intClamped : int = genericClamp<int>(7, 2, 6);  // Expected: 6

    outputBuffer[0] = intMin;      // 3
    outputBuffer[1] = intMax;      // 5
    outputBuffer[2] = intClamped;  // 6

    // Test IArithmetic constraint with floats
    var floatA : float = 2.5f;
    var floatB : float = 4.0f;

    var floatMin : float = genericMinArithmetic<float>(floatA, floatB);  // Expected: 2.5
    var floatMax : float = genericMaxArithmetic<float>(floatA, floatB);  // Expected: 4.0
    var floatClamped : float = genericClamp<float>(5.0f, 1.0f, 3.0f);  // Expected: 3.0

    outputBuffer[3] = int(floatMin * 10);      // 25
    outputBuffer[4] = int(floatMax * 10);      // 40
    outputBuffer[5] = int(floatClamped * 10);  // 30

    // Test IInteger constraint
    var intMinI : int = genericMinInteger<int>(intA, intB);  // Expected: 3
    outputBuffer[6] = intMinI;  // 3

    // Test IFloat constraint
    var floatMaxF : float = genericMaxFloat<float>(floatA, floatB);  // Expected: 4.0
    outputBuffer[7] = int(floatMaxF * 10);  // 40

    // Test that direct calls still work (backward compatibility)
    outputBuffer[8] = min(10, 20);  // 10 (int)
    outputBuffer[9] = int(max(1.5f, 2.5f) * 10);  // 25 (float)

    // Test with uint (unsigned integer)
    var uintA : uint = 8u;
    var uintB : uint = 12u;
    outputBuffer[10] = int(genericMinArithmetic<uint>(uintA, uintB));  // 8
    outputBuffer[11] = int(genericMaxArithmetic<uint>(uintA, uintB));  // 12

    // Test with custom IArithmetic type (uses lessThan fallback)
    var numA : MyNumber = MyNumber(15);
    var numB : MyNumber = MyNumber(7);
    var customMin : MyNumber = genericMinArithmetic<MyNumber>(numA, numB);  // Expected: 7
    var customMax : MyNumber = genericMaxArithmetic<MyNumber>(numA, numB);  // Expected: 15
    outputBuffer[12] = customMin.value;  // 7
    outputBuffer[13] = customMax.value;  // 15
}

