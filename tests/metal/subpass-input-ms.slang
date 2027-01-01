//TEST:SIMPLE(diag=DIAG,exit-code=0, non-exhaustive): -target spirv -stage fragment -entry main

// Test that SubpassInputMS emits a warning on Metal and still compiles.

// METAL-DAG: color(0)
// METAL-NOT: {{\.read\(.*,.*\)}}
// DIAG: warning[E56107]

[vk.input_attachment_index(0)] param inputMS : SubpassInputMS<float4>;

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    { result = inputMS.SubpassLoad(0); return; }
}
