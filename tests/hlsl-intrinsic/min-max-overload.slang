//TEST:SIMPLE(filecheck=CHECK): -stage compute -entry computeMain -target spirv

// Test that min/max with IInteger and IFloat constraints emit optimized intrinsics (issue #9395)
// This verifies that the IArithmetic overload routes to the correct SPIR-V instructions.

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

// Generic min function using IInteger constraint
func genericMin<T : IInteger>(a : T, b : T) -> T
{
    return min(a, b);
}

// Generic max function using IFloat constraint
func genericMax<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

// Generic min/max functions using IArithmetic constraint (works for custom types)
func genericMinArithmetic<T : IArithmetic>(a : T, b : T) -> T
{
    return min(a, b);
}

func genericMaxArithmetic<T : IArithmetic>(a : T, b : T) -> T
{
    return max(a, b);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Keep the operands runtime-dependent so that the operations remain in the SPIR-V at every
    // optimization level.

    // Test IInteger constraint - should emit SMin
    var intA : int = int(dispatchThreadID.x) + 5;
    var intB : int = int(dispatchThreadID.y) + 3;
    var intMin : int = genericMin<int>(intA, intB);
    // CHECK: SMin

    // Test IFloat constraint - should emit NMax
    var floatA : float = float(dispatchThreadID.y) + 2.5f;
    var floatB : float = float(dispatchThreadID.z) + 4.0f;
    var floatMax : float = genericMax<float>(floatA, floatB);
    // CHECK: NMax

    outputBuffer[0] = intMin;
    outputBuffer[1] = int(floatMax * 10);

    // Test direct calls - should also emit optimized intrinsics
    outputBuffer[2] = min(int(dispatchThreadID.z) + 10, int(dispatchThreadID.x) + 20);
    // CHECK: SMin

    outputBuffer[3] =
        int(max(float(dispatchThreadID.x) + 1.5f, float(dispatchThreadID.y) + 2.5f) * 10);
    // CHECK: NMax

    // Test custom IArithmetic type - should use lessThan comparison + Select
    var numA : MyNumber = MyNumber(int(dispatchThreadID.x) + 15);
    var numB : MyNumber = MyNumber(int(dispatchThreadID.z) + 7);
    var customMin : MyNumber = genericMinArithmetic<MyNumber>(numA, numB);
    var customMax : MyNumber = genericMaxArithmetic<MyNumber>(numA, numB);
    // CHECK: OpSLessThan
    // CHECK: OpSelectionMerge

    outputBuffer[4] = customMin.value;  // 7
    outputBuffer[5] = customMax.value;  // 15
}
