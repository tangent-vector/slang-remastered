// Test: Generic methods in interfaces called through dynamic dispatch.
// Verifies that method<T>() specializations dispatch correctly at runtime
// when the concrete interface type is not known at compile time.
// Tests the same generic method called with multiple type arguments (float and int).
// See also: generic-method.slang (constrained with __BuiltinFloatingPointType), issue #9886

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ISerializer
{
    // Unconstrained generic method: no type bound on T
    func identity<T>(value : T) -> T;

    // Constrained generic method with arithmetic type bound
    func doubled<T : __BuiltinArithmeticType>(value : T) -> T;

    // Void generic method: completely unconstrained, no return value
    func process<T>(value : T);
}

struct IdentitySerializer : ISerializer
{
    func identity<T>(value : T) -> T { return value; }
    func doubled<T : __BuiltinArithmeticType>(value : T) -> T { return value + value; }
    func process<T>(value : T) { }
}

struct NegatingSerializer : ISerializer
{
    func identity<T>(value : T) -> T { return value; }
    func doubled<T : __BuiltinArithmeticType>(value : T) -> T { return -(value + value); }
    func process<T>(value : T) { }
}

func makeSerializer(id : int) -> ISerializer
{
    if (id == 0) return IdentitySerializer();
    else return NegatingSerializer();
}

// Test: same generic method called with float argument; 2 possible dispatch targets
func testDoubledFloat(id : int, x : float) -> float
{
    var s : ISerializer = makeSerializer(id);
    return s.doubled<float>(x);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test: same generic method called with int argument; 2 possible dispatch targets
func testDoubledInt(id : int, x : int) -> int
{
    var s : ISerializer = makeSerializer(id);
    return s.doubled<int>(x);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test: unconstrained identity<T> called with float
func testIdentityFloat(id : int, x : float) -> float
{
    var s : ISerializer = makeSerializer(id);
    return s.identity<float>(x);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test: unconstrained identity<T> called with int
func testIdentityInt(id : int, x : int) -> int
{
    var s : ISerializer = makeSerializer(id);
    return s.identity<int>(x);
    // REPORT-DAG: note[E5010{{[23]}}]: generated {{.*}} dynamic dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // id is a runtime value (== 0 for the single thread) so the compiler cannot
    // propagate constants into the helper functions and optimize away the dispatch.

    // doubled<float>: IdentitySerializer returns x+x, NegatingSerializer returns -(x+x)
    outputBuffer[0] = testDoubledFloat(id,     3.0);   // CHECK: 6
    outputBuffer[1] = testDoubledFloat(id + 1, 3.0);   // CHECK: -6

    // doubled<int>: same method, different type argument — dispatch to same 2 types
    outputBuffer[2] = float(testDoubledInt(id,     5)); // CHECK: 10
    outputBuffer[3] = float(testDoubledInt(id + 1, 5)); // CHECK: -10

    // identity<float>: unconstrained generic method, both implementations return value as-is
    outputBuffer[4] = testIdentityFloat(id,     7.0);  // CHECK: 7
    outputBuffer[5] = testIdentityFloat(id + 1, 7.0);  // CHECK: 7

    // identity<int>: same method, different type argument
    outputBuffer[6] = float(testIdentityInt(id,     9)); // CHECK: 9
    outputBuffer[7] = float(testIdentityInt(id + 1, 9)); // CHECK: 9

    // process<T> is void — verify it compiles and can be called through dynamic dispatch
    var s : ISerializer = makeSerializer(id);
    s.process<float>(1.0);
    s.process<int>(42);
}
