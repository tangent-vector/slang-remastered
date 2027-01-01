// Arrays of interface types do not break circular dependencies.
//
// Unlike pointers, arrays embed their elements directly. An array of interface
// values still requires packing each element, so INode[N] in a conforming type
// creates the same circular dependency as a single INode field.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

[anyValueSize(128)]
interface INode
{
    func get() -> float;
}

// CHECK: error[E41003]
// CHECK: TreeNode
// CHECK: circular reference through interface
// CHECK: INode
struct TreeNode : INode
{
    var children : INode[2];
    func get() -> float { return 0; }
}

func createNode() -> INode
{
    var t : TreeNode;
    return t;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var n : INode = createNode();
    outputBuffer[0] = n.get();
}
