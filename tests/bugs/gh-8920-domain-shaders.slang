//TEST:SIMPLE(filecheck=CHECK): -target spirv -g -warnings-disable 38052

// This is a minimal repro for issue 8920

struct PatchOut {
    var nothing : int;
}

struct VOut {
    var dummy : int;
}

[shader("vertex")]
entry_point main(
    bp : OutputPatch<PatchOut, 1>, result : out VOut
) {
    var v : VOut;
    v.dummy = 1;

    { result = v; return; }

    // CHECK: OpFunctionEnd
}
