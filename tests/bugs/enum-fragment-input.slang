//TEST:SIMPLE(filecheck=CHECK):-target spirv -stage fragment -entry main

public enum VertexLayout : uint {
    position = 0,
    color = 1,
    uv = 2
}

struct FragmentInput {
    [SystemValue("Position")] var position : float4;
    var layout : VertexLayout;
}

struct FragmentOutput {
    [SystemValue("Target")] var color : float4;
}

[shader("fragment")]
entry_point main(input : FragmentInput, result : out FragmentOutput) {
    var output : FragmentOutput;
    output.color = float4(float(input.layout), 0, 0, 1);
    { result = output; return; }
}

//CHECK: main