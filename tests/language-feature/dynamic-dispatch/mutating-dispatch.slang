// [mutating] interface methods must pass `this` by inout through the dispatch
// wrapper so the concrete implementation can modify its own state. The wrapper
// unpacks AnyValue → concrete, calls the method, then repacks → AnyValue.
// The tag (witness table ID) remains unchanged since the concrete type doesn't change.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface ICounter
{
    func get() -> int;
    [mutating] func increment();
    [mutating] func add(n : int);
}

struct Counter : ICounter
{
    var value : int;

    func get() -> int { return value; }
    [mutating] func increment() { value++; }
    [mutating] func add(n : int) { value += n; }
}

struct DoubleCounter : ICounter
{
    var value : int;

    func get() -> int { return value; }
    [mutating] func increment() { value += 2; }
    [mutating] func add(n : int) { value += n * 2; }
}

func makeCounter(id : int) -> ICounter
{
    if (id == 0)
        return Counter(0);
    else
        return DoubleCounter(0);
}

// Nested dispatch: IContainer.updateItem copies the ICounter parameter into a
// local var, calls [mutating] increment() on it, then reads the result. This
// exercises [mutating] dynamic dispatch inside another dispatched method.
interface IContainer
{
    [mutating] func updateItem(counter : ICounter);
    func getCached() -> int;
}

struct MyContainer : IContainer
{
    var cached : int;

    [mutating] func updateItem(counter : ICounter)
    {
        var local = counter;
        local.increment();
        cached = local.get();
    }

    func getCached() -> int { return cached; }
}

struct OffsetContainer : IContainer
{
    var cached : int;
    var offset : int;

    [mutating] func updateItem(counter : ICounter)
    {
        var local = counter;
        local.increment();
        cached = local.get() + offset;
    }

    func getCached() -> int { return cached; }
}

func makeContainer(id : int) -> IContainer
{
    if (id == 0)
        return MyContainer(0);
    else
        return OffsetContainer(0, 100);
}

func mutateViaInout(counter : inout ICounter)
{
    counter.add(7);
//REPORT: generated dynamic dispatch code for this site. 2 possible types
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // --- Test 1: Direct [mutating] calls on interface-typed local (Counter) ---
    // id == 0 at runtime with [numthreads(1,1,1)], but compiler doesn't know that.
    var c = makeCounter(id);

    c.increment();
    outputBuffer[0] = c.get();      // Counter: 0 + 1 = 1
    // CHECK: 1

    c.add(5);
    outputBuffer[1] = c.get();      // Counter: 1 + 5 = 6
    // CHECK: 6

    // --- Test 2: Direct [mutating] calls on interface-typed local (DoubleCounter) ---
    var d = makeCounter(id + 1);

    d.increment();
    outputBuffer[2] = d.get();      // DoubleCounter: 0 + 2 = 2
    // CHECK: 2

    d.add(3);
    outputBuffer[3] = d.get();      // DoubleCounter: 2 + 6 = 8
    // CHECK: 8

    // --- Test 3: Multiple increments to verify state accumulates ---
    var e = makeCounter(id);
    e.increment();
    e.increment();
    e.increment();
    outputBuffer[4] = e.get();      // Counter: 3
    // CHECK: 3

    // --- Test 4: [mutating] on interface passed as inout parameter ---
    var f = makeCounter(id);
    f.add(10);
    mutateViaInout(f);
    outputBuffer[5] = f.get();      // Counter: 10 + 7 = 17
    // CHECK: 17

    // --- Test 5: Nested dispatch — [mutating] on ICounter inside dispatched IContainer method ---
    var g = makeCounter(id);
    g.add(42);
    var container = makeContainer(id);
    container.updateItem(g);                    // updateItem copies counter, calls increment(), reads get()
    outputBuffer[6] = container.getCached();    // MyContainer: local.increment() on Counter(42) → 43
    // CHECK: 43

    // --- Test 5b: Nested dispatch — OffsetContainer path ---
    var g2 = makeCounter(id);
    g2.add(10);
    var container2 = makeContainer(id + 1);
    container2.updateItem(g2);                    // OffsetContainer: local.increment() on Counter(10) → 11, + offset 100
    outputBuffer[7] = container2.getCached();     // OffsetContainer: 11 + 100 = 111
    // CHECK: 111

    // --- Test 6: Mutation after copy does not affect original (value semantics) ---
    var h = makeCounter(id);
    h.add(100);
    var copy = h;
    copy.add(50);
    outputBuffer[8] = h.get();     // original: still 100
    // CHECK: 100
    outputBuffer[9] = copy.get();  // copy: 100 + 50 = 150
    // CHECK: 150
}
