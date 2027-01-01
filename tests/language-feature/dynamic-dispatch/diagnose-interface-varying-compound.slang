// Compound types containing interface-typed members (nested structs, arrays,
// Optional) are also invalid as varying parameters. The existential data
// embedded inside these compound types cannot be interpolated.

//TEST:SIMPLE(filecheck=CHK1,exit-code=2): -target spirv -entry vertexStructMain -stage vertex
//TEST:SIMPLE(filecheck=CHK2,exit-code=2): -target spirv -entry vertexArrayMain -stage vertex
//TEST:SIMPLE(filecheck=CHK3,exit-code=2): -target spirv -entry vertexOptionalMain -stage vertex

interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var x : float;
    func getValue() -> float { return x; }
}

// Scenario 1: Struct containing an interface field used as varying.
struct VaryingData
{
    var normal : float3;
    var material : IFoo;
}

struct VertexOutputStruct
{
    var data : VaryingData;
    // CHK1: error[E39028]
    // CHK1: parameter 'material' is not a valid varying parameter
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point vertexStructMain(position : float3, result : out VertexOutputStruct)
{
    var output : VertexOutputStruct;
    var a : ImplA;
    a.x = 1.0;
    output.data.normal = float3(0, 1, 0);
    output.data.material = a;
    output.pos = float4(position, 1.0);
    { result = output; return; }
}

// Scenario 2: Array of interface type as varying field.
struct VertexOutputArray
{
    var foos : IFoo[2];
    // CHK2: error[E39028]
    // CHK2: parameter 'foos' is not a valid varying parameter
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point vertexArrayMain(position : float3, result : out VertexOutputArray)
{
    var output : VertexOutputArray;
    var a : ImplA; var b : ImplA;
    a.x = 1.0;
    b.x = 2.0;
    output.foos[0] = a;
    output.foos[1] = b;
    output.pos = float4(position, 1.0);
    { result = output; return; }
}

// Scenario 3: Optional<IFoo> as varying field.
struct VertexOutputOptional
{
    var foo : Optional<IFoo>;
    // CHK3: error[E39028]
    // CHK3: parameter 'foo' is not a valid varying parameter
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point vertexOptionalMain(position : float3, result : out VertexOutputOptional)
{
    var output : VertexOutputOptional;
    var a : ImplA;
    a.x = 1.0;
    output.foo = Optional<IFoo>(a);
    output.pos = float4(position, 1.0);
    { result = output; return; }
}
