// Positive control for the "multiple depth output" diagnostic (E30705): a fragment entry point
// that declares exactly one depth output must still compile without error. This guards against
// the multiplicity check (added in validateEntryPoint) firing on the legal single-depth case.
//
// Uses the FileCheck runner rather than a `diag=` test so the negation has real force: under
// a `diag=` test a `//<prefix>-NOT:` line is parsed as an ordinary comment (the annotation parser
// only recognizes exactly `//<prefix>:`), so it would assert nothing. The positive OpEntryPoint
// match below additionally proves real SPIR-V was produced — impossible if E30705 had aborted
// compilation. (Do not spell the FileCheck prefix + colon literally anywhere in this prose:
// FileCheck scans the whole file, so a stray one becomes a live directive and fails the run —
// which is exactly what this comment previously did.)

//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -entry main -stage fragment
//TEST:SIMPLE(filecheck=RETONLY):-target spirv-asm -entry retOnly -stage fragment

struct FSOut
{
    [SystemValue("Target")] var color : float;
}

// Single depth output on an `out` parameter, alongside a non-depth return-struct field.
[shader("fragment")]
entry_point main(x : float, [SystemValue("DepthGreaterEqual")] depth : out float, result : out FSOut)
{
    depth = x + 1.0;
    var o : FSOut;
    o.color = x;
    { result = o; return; }
}
//CHECK-NOT: E30705
//CHECK: OpEntryPoint

struct DepthOnly
{
    [SystemValue("Depth")] var d : float;
    [SystemValue("Target")] var color : float;
}

// Single depth output living solely in a return-struct field must also compile clean: the
// collector recurses into the struct but finds exactly one depth output.
[shader("fragment")]
entry_point retOnly(x : float, result : out DepthOnly)
{
    var o : DepthOnly;
    o.d = x + 1.0;
    o.color = x;
    { result = o; return; }
}
//RETONLY-NOT: E30705
//RETONLY: OpEntryPoint
