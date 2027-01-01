//TEST:SIMPLE(diag=CHECK):
// use read-only property as l-value

struct MyType
{
    property prop : float3 { get { return float3(1, 2, 3);}}
}

func test()
{
    var t : MyType;
    t.prop.x += 1.0;
//CHECK:   ^ argument must be l-value
//CHECK:   ^ argument passed to parameter '0' must be l-value.
}
