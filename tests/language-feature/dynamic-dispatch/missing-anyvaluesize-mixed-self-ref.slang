// Auto-inference of AnyValue size with a mix of self-referential and
// non-self-referential implementations.
//
// The inference algorithm in inferAnyValueSizeWhereNecessary() has two passes:
// 1. Compute max size from non-self-referential implementations (base case).
// 2. Set the AnyValue size, then compute sizes of self-referential
//    implementations that contain INode* (pointer to interface).
//
// LeafNode and DataNode are non-self-referential (they set the base size),
// while LinkedNode is self-referential (it contains INode*). This extends
// coverage beyond interface-ptr-in-impl.slang which only has two implementations.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=REPORT):-target spirv -stage compute -entry computeMain -report-dynamic-dispatch-sites
//TEST:SIMPLE(filecheck=SIZE):-target spirv-asm -stage compute -entry computeMain -dump-ir-after inferAnyValueSizeWhereNecessary

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// No [anyValueSize] -- compiler infers using two-pass algorithm.
interface INode
{
    func getValue() -> int;
}

// Non-self-referential: 4 bytes (1 int)
struct LeafNode : INode
{
    var value : int;
    func getValue() -> int { return value; }
}

// Non-self-referential: 12 bytes (3 ints) -- drives the base size
struct DataNode : INode
{
    var x : int;
    var y : int;
    var z : int;
    func getValue() -> int { return x + y + z; }
}

// Self-referential: contains INode* (pointer to interface).
// Its AnyValue storage is computed in the second inference pass,
// after the base size is determined from LeafNode/DataNode.
struct LinkedNode : INode
{
    var value : int;
    var next : INode*;
    func getValue() -> int { return value; }
}

func createNode(id : uint) -> INode
{
    var n : INode;
    if (id == 0)
    {
        var leaf : LeafNode;
        leaf.value = 10;
        n = leaf;
    }
    else if (id == 1)
    {
        var data : DataNode;
        data.x = 1;
        data.y = 2;
        data.z = 3;
        n = data;
    }
    else if (id == 2)
    {
        var linked : LinkedNode;
        linked.value = 42;
        linked.next = nullptr;
        n = linked;
    }
    else
    {
        var fallback : LeafNode;
        fallback.value = -1;
        n = fallback;
    }
    return n;
}

[shader("compute")]
[numthreads(3, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var n : INode = createNode(dispatchThreadID.x);
    outputBuffer[dispatchThreadID.x] = n.getValue();
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 3 possible types:
}
// Verify inferred AnyValueSize and struct sizes via IR dump.
// SIZE: AnyValueSize(16 : Int)
// SIZE: SizeAndAlignment({{.*}}, 4 : Int64, {{.*}})
// SIZE: struct %LeafNode
// SIZE: SizeAndAlignment({{.*}}, 12 : Int64, {{.*}})
// SIZE: struct %DataNode
// SIZE: SizeAndAlignment({{.*}}, 16 : Int64, {{.*}})
// SIZE: struct %LinkedNode
// LeafNode: value = 10
// DataNode: x+y+z = 1+2+3 = 6
// LinkedNode: value = 42 (next is nullptr, not dereferenced)
// CHECK: 10
// CHECK: 6
// CHECK: 42
