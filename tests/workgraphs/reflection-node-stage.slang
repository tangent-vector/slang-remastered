//TEST:REFLECTION(filecheck=CHECK): -target spirv -stage node -entry main -profile lib_6_8 -experimental-feature -no-codegen
import experimental.workgraph;

struct GridData
{
    [SystemValue("DispatchGrid")] var grid : uint3;
}

[shader("node")]
[NodeLaunch("broadcasting")]
[NodeDispatchGrid(1, 1, 1)]
[numthreads(1, 1, 1)]
entry_point main(input : DispatchNodeInputRecord<GridData>)
{
}

//CHECK: "name": "main",
//CHECK-NEXT: "stage": "node",
