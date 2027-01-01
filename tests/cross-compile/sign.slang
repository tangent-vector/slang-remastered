// sign.slang

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-assembly -entry main -stage fragment

// Test cross compilation of the sign function

// SPIRV: FSign
// DXIL: define void @main

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    var s : float4 = sign(float4(1.5, 1.0, -1.5, -1.0));
    { result = s; return; }
}

