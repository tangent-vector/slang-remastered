// The shim cannot describe these entry points to the rest of the compiler yet, and it
// reports each of them as not supported. The CTest test
// `slangc-remastered-reports-unsupported-entry-points`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file and expects the
// four reports in the order of the declarations.

entry_point withoutShaderAttribute() {}

[shader("geometry")]
entry_point ofGeometryStage() {}

[shader("fragment")]
entry_point withParameter(value : Int) {}

[shader("fragment")]
entry_point withGenericParameter<T>() {}
