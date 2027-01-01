//TEST:SIMPLE(filecheck=CHECK): -target spirv
// CHECK: OpEntryPoint
func breaker()->float {
    var x: float;
    for (var i : int = 0; i < 1; ++i) {
        if (true) {
        } else {
            x = 0.0;
        }
    }
    return x;
}

[shader("fragment")]
entry_point fragment([SystemValue("Position")] in : float4, [SystemValue("Target")] result : out float4)
{
    let res = breaker();
    { result = float4(0, 0, 0, 0); return; }
}
