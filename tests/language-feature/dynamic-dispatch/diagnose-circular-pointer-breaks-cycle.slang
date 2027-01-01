// Pointer types break dependency cycles for dynamic dispatch.
//
// A struct conforming to an interface may contain a pointer to that interface
// without creating a circular dependency, because pointers have fixed size and
// do not embed the pointee inline.

//TEST:SIMPLE(filecheck=CHECK): -target spirv
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3000: unrecognized identifier 'Ptr'
// TODO: Remove `no-downstream-validation` when the WGSL output is valid.
// A pointer field emits `ptr<, T>` without an address space.

[anyValueSize(16)]
interface INode
{
    func get() -> float;
}

struct PtrNode : INode
{
    var child : INode*;
    func get() -> float { return 0; }
}

struct LeafNode : INode
{
    var value : float;
    func get() -> float { return value; }
}

func createPtrNode() -> INode
{
    var p : PtrNode;
    return p;
}

func createLeaf() -> INode
{
    var leaf : LeafNode;
    leaf.value = 42.0;
    return leaf;
}

param outputBuffer : RWStructuredBuffer<float>;

// CHECK-NOT: error[E
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var n : INode = createPtrNode();
    var m : INode = createLeaf();
    outputBuffer[0] = n.get() + m.get();
}
