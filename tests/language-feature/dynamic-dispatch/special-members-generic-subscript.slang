//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test for GitHub issue #9887: Dynamic Dispatch of Special Members — Generic Subscript
// Verifies that a generic subscript operator __subscript<T>(T index) -> float works
// correctly through dynamic dispatch with multiple type arguments for T.
//
// The same generic subscript is called with T=int, T=float, and T=uint at different
// call sites, each generating its own dispatch function (similar to generic methods).

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ILookup
{
    subscript<T>(index : T) -> float { get; }
}

// ImplA: returns _val + _bonus regardless of index
struct ImplA : ILookup
{
    var _val : float;
    var _bonus : float;

    subscript<T>(index : T) -> float
    {
        get { return _val + _bonus; }
    }
}

// ImplB: returns _val * _scale regardless of index
struct ImplB : ILookup
{
    var _val : float;
    var _scale : float;

    subscript<T>(index : T) -> float
    {
        get { return _val * _scale; }
    }
}

// ImplA(5.0, 2.0) -> subscript returns 5.0 + 2.0 = 7.0
// ImplB(3.0, 4.0) -> subscript returns 3.0 * 4.0 = 12.0
func makeObj(id : int) -> ILookup
{
    if (id == 0) { var a : ImplA; a._val = 5.0; a._bonus = 2.0; return a; }
    else { var b : ImplB; b._val = 3.0; b._scale = 4.0; return b; }
}

func testInt(id : int) -> float
{
    var obj : ILookup = makeObj(id);
    return obj[int(0)];   // T=int
    // REPORT-DAG: :[[# @LINE-1]]:{{.*}}
    // REPORT-DAG: note{{.*}}: generated {{.*}} dispatch code{{.*}} 2 possible types:
}

func testFloat(id : int) -> float
{
    var obj : ILookup = makeObj(id);
    return obj[float(0.5)]; // T=float — separate dispatch function from T=int
    // REPORT-DAG: :[[# @LINE-1]]:{{.*}}
    // REPORT-DAG: note{{.*}}: generated {{.*}} dispatch code{{.*}} 2 possible types:
}

func testUint(id : int) -> float
{
    var obj : ILookup = makeObj(id);
    return obj[uint(2)];  // T=uint — another separate dispatch function
    // REPORT-DAG: :[[# @LINE-1]]:{{.*}}
    // REPORT-DAG: note{{.*}}: generated {{.*}} dispatch code{{.*}} 2 possible types:
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // ImplA (id=0): all subscript calls return 7.0
    outputBuffer[0] = testInt(id);    // CHECK: 7.0
    outputBuffer[1] = testFloat(id);  // CHECK: 7.0
    outputBuffer[2] = testUint(id);   // CHECK: 7.0

    // ImplB (id+1=1): all subscript calls return 12.0
    outputBuffer[3] = testInt(id + 1);    // CHECK: 12.0
    outputBuffer[4] = testFloat(id + 1);  // CHECK: 12.0
    outputBuffer[5] = testUint(id + 1);   // CHECK: 12.0
}
