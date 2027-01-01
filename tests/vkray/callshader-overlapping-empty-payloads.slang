// Inner and Outer are both independent callable payloads, and Inner is also a field of Outer.
// Each physical payload must have one uint, even though Outer contains Inner. Its layout
// must match independently compiled callable entries, and must not depend on caller source order.
// Separate boundary carriers leave both shared logical types unchanged.

//TEST:SIMPLE(filecheck=SPIRV): -stage raygeneration -entry rgen -target spirv -validate-ir

struct Inner
{
}

struct Outer
{
    var inner : Inner;
}

[shader("callable")]
entry_point innerCallee(payload : inout Inner)
{
}

[shader("callable")]
entry_point outerCallee(payload : inout Outer)
{
}

[shader("raygeneration")]
entry_point rgen()
{
    var inner : Inner;
    var outer : Outer;
    CallShader(0, inner);
    CallShader(1, outer);
}

[shader("raygeneration")]
entry_point rgenReversed()
{
    var outer : Outer;
    var inner : Inner;
    CallShader(1, outer);
    CallShader(0, inner);
}

// Both logical types may share the same dummy type. No original inner field may gain storage.
// HLSL-NOT: inner_{{[0-9]+}};
// HLSL: struct {{[A-Za-z0-9_]+}}
// HLSL-NEXT: {
// HLSL-NEXT: uint _slang_dummy{{[A-Za-z0-9_]*}};
// HLSL-NEXT: };
// HLSL-NOT: inner_{{[0-9]+}};
// HLSL: CallShader(0U, {{[A-Za-z0-9_]+}});
// HLSL: CallShader(1U, {{[A-Za-z0-9_]+}});
// HLSL-NOT: inner_{{[0-9]+}};
// HLSL_REVERSED-NOT: inner_{{[0-9]+}};
// HLSL_REVERSED: struct {{[A-Za-z0-9_]+}}
// HLSL_REVERSED-NEXT: {
// HLSL_REVERSED-NEXT: uint _slang_dummy{{[A-Za-z0-9_]*}};
// HLSL_REVERSED-NEXT: };
// HLSL_REVERSED-NOT: inner_{{[0-9]+}};
// HLSL_REVERSED: CallShader(1U, {{[A-Za-z0-9_]+}});
// HLSL_REVERSED: CallShader(0U, {{[A-Za-z0-9_]+}});
// HLSL_REVERSED-NOT: inner_{{[0-9]+}};
// HLSL_CALLEE: struct [[carrier:[A-Za-z0-9_]+]]
// HLSL_CALLEE-NEXT: {
// HLSL_CALLEE-NEXT: uint _slang_dummy{{[A-Za-z0-9_]*}};
// HLSL_CALLEE-NEXT: };
// HLSL_CALLEE: void {{innerCallee|outerCallee}}(inout [[carrier]] {{[A-Za-z0-9_]+}})
// DXIL: define void @

// SPIRV: %[[uint:[A-Za-z0-9_]+]] = OpTypeInt 32 0
// SPIRV: %[[carrier:[A-Za-z0-9_]+]] = OpTypeStruct %[[uint]]{{$}}
// SPIRV: %[[pointer:[A-Za-z0-9_]+]] = OpTypePointer CallableDataKHR %[[carrier]]
// SPIRV: = OpVariable %[[pointer]] CallableDataKHR
// SPIRV-COUNT-2: OpExecuteCallableKHR %{{[0-9A-Za-z_]+}} %{{[0-9A-Za-z_]+}}
// GLSL-NOT: inner_{{[0-9]+}};
// GLSL: struct {{[A-Za-z0-9_]+}}
// GLSL-NEXT: {
// GLSL-NEXT: uint _slang_dummy{{[A-Za-z0-9_]*}};
// GLSL-NEXT: };
// GLSL-NOT: inner_{{[0-9]+}};
// GLSL: callableDataEXT
// GLSL: executeCallableEXT(
// GLSL: executeCallableEXT(
// GLSL-NOT: inner_{{[0-9]+}};
