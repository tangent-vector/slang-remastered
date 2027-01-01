// Tests 'inputloc' for vertex shader attribute inputs.
// Sets a float2 vertex attribute at location 0, breaks inside the entry point,
// and inspects the computed local variable derived from the input.
//TEST:SPVDB_DEBUGGER(filecheck=SPVDB): -entry main -stage vertex

struct VS_Out
{
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point main(inPos : float2, result : out VS_Out)
{
    var scaled : float2 = inPos * 2.0;   // line 14
    var o : VS_Out;
    o.pos = float4(scaled, 0.0, 1.0);
    { result = o; return; }
}

// SPVDB-CMD: inputloc 0 [1.5, 2.5]
// SPVDB-CMD: break vertex-shader.slang 16
// SPVDB-CMD: run
// SPVDB-CMD: location
// SPVDB-CMD: locals
// SPVDB-CMD: run

// Break at line 16 so 'scaled' (computed on line 14) is in the DebugValue stream.
// SPVDB: stopped: Breakpoint
// SPVDB: location: {{.*}}vertex-shader.slang:16
// SPVDB: local: scaled = (3, 5)
// SPVDB: stopped: EntryFinished
