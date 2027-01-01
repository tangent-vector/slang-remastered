//TEST:SIMPLE(filecheck=CHECK): -target spirv -g2 -stage compute -entry computeMain

// Test that SPIRV debug information is correctly generated for functions
// defined via __include vs directly in the module file.
//
// This is a minimal reproduction case for the bug where functions from
// __include files are missing DebugFunctionDefinition.

import simple_module;

param outputBuffer : RWStructuredBuffer<int>;

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // TestFunctionA is defined in simple-module-impl.slang via __include
    var a : int = TestFunctionA(3);
    // TestFunctionB is defined directly in simple-module.slang
    var b : int = TestFunctionB(4);
    outputBuffer[0] = a;
    outputBuffer[1] = b;
}

// Verify DebugFunctionDefinition for TestFunctionB (defined directly in module file)
// CHECK-DAG: [[TESTFUNCB_STR:%[0-9]+]] = OpString "TestFunctionB"
// CHECK-DAG: [[TESTFUNCB_FUNC:%[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugFunction [[TESTFUNCB_STR]]
// CHECK-DAG: OpExtInst %void %{{[0-9]+}} DebugFunctionDefinition [[TESTFUNCB_FUNC]] %TestFunctionB

// Verify DebugFunctionDefinition for TestFunctionA (defined via __include)
// CHECK-DAG: [[TESTFUNCA_STR:%[0-9]+]] = OpString "TestFunctionA"
// CHECK-DAG: [[TESTFUNCA_FUNC:%[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugFunction [[TESTFUNCA_STR]]
// CHECK-DAG: OpExtInst %void %{{[0-9]+}} DebugFunctionDefinition [[TESTFUNCA_FUNC]] %TestFunctionA
