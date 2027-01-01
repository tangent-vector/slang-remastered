//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -g2

struct TestType
{
    var memberA : float;
    var memberB : float3;
    var arrayVal : float[10];
    var memberC : RWStructuredBuffer<float>;
    func getValue() -> float
    {
        return memberA;
    }
}
param result : RWStructuredBuffer<float>;
[shader("compute")]
entry_point main([SystemValue("DispatchThreadID")] id : int)
{
    var t : TestType;
    t.memberA = 1.0;
    t.arrayVal[id] = 2;
    result[0] = t.arrayVal[id];
}

// CHECK: OpExtInst %void {{.*}} DebugExpression
// CHECK: DebugTypeMember
// CHECK: DebugTypeComposite
// CHECK: DebugFunctionDefinition
// CHECK: DebugScope
// CHECK: DebugDeclare
// CHECK: DebugLine
