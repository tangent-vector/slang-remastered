// A concrete struct that implements an interface can be used as a varying
// parameter because it is a fully resolved type with known layout. The
// compiler correctly distinguishes between interface-typed varying (invalid)
// and concrete-type-implementing-interface varying (valid).

//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry vertexMain -stage vertex
//TEST:SIMPLE(filecheck=FRAG): -target spirv -entry fragmentMain -stage fragment

interface IFoo
{
    func getValue() -> float;
}

struct FooImpl : IFoo
{
    var x : float;
    func getValue() -> float { return x; }
}

struct VertexOutput
{
    var foo : FooImpl;
    [SystemValue("Position")] var pos : float4;
}

// CHECK: vertexMain
[shader("vertex")]
entry_point vertexMain(position : float3, result : out VertexOutput)
{
    var output : VertexOutput;
    output.foo.x = 1.0;
    output.pos = float4(position, 1.0);
    { result = output; return; }
}

// FRAG: fragmentMain
[shader("fragment")]
entry_point fragmentMain(input : VertexOutput, [SystemValue("Target")] result : out float4)
{
    { result = float4(input.foo.getValue(), 0, 0, 1); return; }
}
