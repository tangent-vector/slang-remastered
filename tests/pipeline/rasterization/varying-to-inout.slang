// Test passing a varying parameter direclty to an inout parameter.

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

// CHECK: OpEntryPoint Fragment %main "main"
struct PS_IN
{
    [SystemValue("Position")] var pos : float4;
    var color : float4;
}

func test(v : inout PS_IN)
{
    v.color = v.color + v.pos.x;
}

[shader("fragment")]
entry_point main(psIn : PS_IN, [SystemValue("Target")] result : out float4)
{
    var psIn : PS_IN = psIn;
    test(psIn);
    { result = psIn.color; return; }
}
