//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//
// Property setters and subscript setters through dynamic dispatch.
//
// Verifies that setting properties and subscripts on an interface-typed variable
// (dynamic dispatch) correctly repacks the modified value back into AnyValue storage.
//

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFullFeatured
{
    property value : float { get; set; }
    subscript(i : int) -> float { get; set; }
}

struct ImplA : IFullFeatured
{
    var _val : int;
    var _storage : float;
    property value : float
    {
        get { return float(_val); }
        set { _val = int(newValue); }
    }
    subscript(i : int) -> float
    {
        get { return _storage; }
        set { _storage = newValue; }
    }
}

struct ImplB : IFullFeatured
{
    var _val : int;
    var _storage : float;
    var _scale : float;
    property value : float
    {
        get { return float(_val) * _scale; }
        set { _val = int(newValue / _scale); }
    }
    subscript(i : int) -> float
    {
        get { return _storage * _scale; }
        set { _storage = newValue / _scale; }
    }
}

func makeObj(id : int) -> IFullFeatured
{
    if (id == 0) { var a : ImplA; a._val = 10; a._storage = 0.0; return a; }
    else { var b : ImplB; b._val = 20; b._storage = 0.0; b._scale = 2.0; return b; }
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var obj : IFullFeatured = makeObj(id);

    // Property setter through dynamic dispatch
    obj.value = 5.0;

    // Subscript setter through dynamic dispatch
    obj[0] = 3.0;

    // CHECK: 5.0
    outputBuffer[0] = obj.value;
    // CHECK: 3.0
    outputBuffer[1] = obj[0];
}
