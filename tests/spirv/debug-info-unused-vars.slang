//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -g2

// Test that unused variables & functions aren't removed when debug info is enabled.

func TestFunc()
{
    var m : float2x3 = float2x3(
        1.0, 2.0, 3.0,
        4.0, 5.0, 6.0
    );

    var a : float = m[1][0];
    var b : float = m[0][1];
    var c : float = a + b;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    TestFunc();
}

// CHECK: OpExtInst %void {{.*}} DebugExpression
// CHECK: DebugLocalVariable
// CHECK: DebugLine