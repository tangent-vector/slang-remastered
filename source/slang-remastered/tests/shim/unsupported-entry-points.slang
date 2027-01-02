// The shim cannot describe these entry points to the rest of the compiler yet, and it
// reports each of them as not supported. The CTest test
// `slangc-remastered-reports-unsupported-entry-points`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file and expects the
// reports in the order of the declarations. The shim reports each parameter that it
// cannot describe, so `withTwoParametersWithoutRateOrSystemValue` gets two reports, and
// every other entry point gets one.

entry_point withoutShaderAttribute() {}

[shader("geometry")]
entry_point ofGeometryStage() {}

[shader("fragment")]
entry_point withOutParameter(value : out Int) {}

[shader("fragment")]
entry_point withTupleParameter(value : (Int, Int)) {}

[shader("compute")]
entry_point withTwoParametersWithoutRateOrSystemValue(first : Int, second : Float) {}

[shader("fragment")]
entry_point withBufferParameterWithoutRate(values : StructuredBuffer<Int>) {}

[shader("compute")]
entry_point withUniformSystemValue([SystemValue("GroupIndex")] @Uniform index : UInt) {}

[shader("fragment")]
entry_point withGenericParameter<T>() {}
