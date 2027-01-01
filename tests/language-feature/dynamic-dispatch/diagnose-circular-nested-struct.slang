// Circular dependencies through nested structs are also detected.
//
// The circularity check traces through struct fields recursively. If a
// conforming type contains a struct that contains the interface type, this
// creates the same cycle as a direct interface field.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

[anyValueSize(64)]
interface INode
{
    func get() -> float;
}

struct InnerData
{
    var node : INode;
}

// CHECK: error[E41003]
// CHECK: OuterNode
// CHECK: circular reference through interface
// CHECK: INode
struct OuterNode : INode
{
    var inner : InnerData;
    func get() -> float { return 0; }
}

func createNode() -> INode
{
    var o : OuterNode;
    return o;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var n : INode = createNode();
    outputBuffer[0] = n.get();
}
