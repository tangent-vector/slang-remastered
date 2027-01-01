//TEST:SIMPLE(filecheck=CHECK):-target spirv

// CHECK: OpEntryPoint

struct Foo{ var v : float4; }

[shader("vertex")]
entry_point vert(in : Foo, o : Foo, [SystemValue("Position")] result : out float4)
{
    { result = in.v; return; }
}