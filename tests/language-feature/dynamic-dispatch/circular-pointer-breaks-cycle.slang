// Pointers to interface types break circular dependencies in dynamic dispatch.
//
// When a struct conforms to an interface used for dynamic dispatch, it must be packable
// into a fixed-size tagged union for dynamic dispatch. Self-referential structs
// containing the interface type directly would create infinite recursion during
// packing. However, pointers have a fixed size regardless of their target type,
// so using `INode*` instead of `INode` breaks the cycle and allows the struct
// to have a finite, packable size.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=output
param output : RWStructuredBuffer<float>;

[anyValueSize(32)]
interface INode
{
    func getValue() -> float;
}

struct LeafNode : INode
{
    var value : float;
    func getValue() -> float { return value; }
}

struct TreeNode : INode
{
    var value : float;
    var left : INode*;   // Pointer breaks the cycle - fixed size regardless of target
    var right : INode*;
    func getValue() -> float { return value; }
}

func makeNode(id : uint) -> INode
{
    if (id == 0)
    {
        var leaf : LeafNode;
        leaf.value = 42.0;
        return leaf;
    }
    else
    {
        var tree : TreeNode;
        tree.value = 100.0;
        tree.left = nullptr;
        tree.right = nullptr;
        return tree;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var node : INode = makeNode(0);
    output[0] = node.getValue();
}

// CHECK: 42.0
