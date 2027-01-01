//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -g2

struct TestType
{
    var memberA : float;
    var memberB : float3;
    var memberC : RWStructuredBuffer<float>;
    func getValue() -> float
    {
        return memberA;
    }
}
param result : RWStructuredBuffer<float>;
[shader("compute")]
entry_point main()
{
    var t : TestType;
    t.memberA = 1.0;
    t.memberB = float3(1, 2, 3);
    t.memberC = result;
    var val = t.getValue();
    result[0] = val + t.memberB.x;
}

// CHECK: OpExtInst %void {{.*}} DebugExpression
// CHECK: DebugTypeMember
// CHECK: DebugTypeComposite
// CHECK: DebugFunctionDefinition
// CHECK: DebugScope
// CHECK: DebugLine
// CHECK: DebugDeclare
