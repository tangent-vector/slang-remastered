//TEST:SIMPLE(filecheck=CHECK):-target spirv

// This test is to test that PartlyDiffable.Differential is synthesized
// with correct scope. If not, the constructor for it will be wrong, and
// slang will generate wrong code, the downstream compiler will fail to
// compile.

// CHECK: OpEntryPoint Fragment

struct PartlyDiffable : IDifferentiable
{
    var i : int;
    var q : float;
}


func breaker(x : PartlyDiffable.Differential) {
    return;
}


[shader("fragment")]
entry_point fragment([SystemValue("Position")] in : float4, [SystemValue("Target")] result : out float4)
{
    if (PartlyDiffable.Differential(0).q == 0) {
        { result = float4(0); return; }
    } else {
        { result = float4(1); return; }
    }
}
