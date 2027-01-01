//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// Test: Accessing an associated type through a dynamically dispatched interface value.
// The compiler should resolve obj.Element correctly even when obj's concrete type
// is determined at runtime.
//
// Scenarios tested:
//   1. Reading via associated type: obj.Element x = obj.get()
//   2. Passing associated type value to non-mutating method: obj.process(x)
//   3. Multiple concrete implementations with different Element types
//
// Known limitation: passing associated type value to [mutating] method obj.set(x)
// fails with type mismatch error 30019. See assoc-type-mutating-method.slang.
//

interface IContainer
{
    associatedtype Element;
    func get() -> Element;
    [mutating] func set(e : Element);
    func process(e : Element) -> float;  // Non-mutating: accept associated type and return float
    func toFloat() -> float;           // Convert stored value to float for test verification
}

struct IntContainer : IContainer
{
    typealias Element = int;
    var val : int;

    init(v : int) { val = v; }

    func get() -> int { return val; }
    [mutating] func set(e : int) { val = e; }
    func process(e : int) -> float { return float(e) + 0.5; }
    func toFloat() -> float { return float(val); }
}

struct FloatContainer : IContainer
{
    typealias Element = float;
    var val : float;

    init(v : float) { val = v; }

    func get() -> float { return val; }
    [mutating] func set(e : float) { val = e; }
    func process(e : float) -> float { return e * 2.0; }
    func toFloat() -> float { return val; }
}

func makeContainer(id : int) -> IContainer
{
    if (id == 0)
        return IntContainer(42);
    else
        return FloatContainer(3.5);
}

// Test read via associated type
func testRead(id : int) -> float
{
    let obj = makeContainer(id);
    var x : obj.Element = obj.get();  // Read via associated type
    return obj.toFloat();
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

// Test passing associated type value to non-mutating method
func testProcess(id : int) -> float
{
    let obj = makeContainer(id);
    var x : obj.Element = obj.get();     // Read via associated type
    return obj.process(x);         // Pass associated type value to non-mutating method
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE-2]]:
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // Test 1: IntContainer - read via associated type
    outputBuffer[0] = testRead(0);  // CHECK: 42.0

    // Test 2: FloatContainer - read via associated type
    outputBuffer[1] = testRead(1);  // CHECK: 3.5

    // Test 3: IntContainer - pass associated type to non-mutating method
    // IntContainer.process(42) = float(42) + 0.5 = 42.5
    outputBuffer[2] = testProcess(0);  // CHECK: 42.5

    // Test 4: FloatContainer - pass associated type to non-mutating method
    // FloatContainer.process(3.5) = 3.5 * 2.0 = 7.0
    outputBuffer[3] = testProcess(1);  // CHECK: 7.0

    // Test 5: Inline read pattern - IntContainer
    {
        let c = makeContainer(0);
        var val : c.Element = c.get();
        outputBuffer[4] = c.toFloat();  // CHECK: 42.0
    }

    // Test 6: Inline read pattern - FloatContainer
    {
        let c = makeContainer(1);
        var val : c.Element = c.get();
        outputBuffer[5] = c.toFloat();  // CHECK: 3.5
    }

    // Test 7: Inline process pattern - IntContainer
    {
        let c = makeContainer(0);
        var val : c.Element = c.get();
        outputBuffer[6] = c.process(val);  // CHECK: 42.5
    }

    // Test 8: Inline process pattern - FloatContainer
    {
        let c = makeContainer(1);
        var val : c.Element = c.get();
        outputBuffer[7] = c.process(val);  // CHECK: 7.0
    }
}
