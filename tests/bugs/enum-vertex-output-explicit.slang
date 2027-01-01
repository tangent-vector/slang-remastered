//TEST:SIMPLE(filecheck=CHECK):-target spirv -stage vertex -entry main

public enum VertexLayout : uint {
    position = 0,
    color = 1,
    uv = 2
}

struct VertexInput {
    var position : float3;
    var color : uint;
    var uv : float2;
}

public struct VertexOutput {
    [SystemValue("Position")] var position : float4;
    var layout : VertexLayout;
}

[shader("vertex")]
entry_point main(input : VertexInput, result : out VertexOutput) {
    var output : VertexOutput;
    output.position = float4(0);
    output.layout = VertexLayout.position;
    { result = output; return; }
}

//CHECK: main