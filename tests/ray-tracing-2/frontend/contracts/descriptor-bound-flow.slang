//TEST:SIMPLE: -experimental-feature -entry main -stage compute -target spirv -no-codegen

import slang.raytracing.portable;

struct TestTraceContext : rt.ITraceContext
{
    typealias AccelerationStructure = rt.AccelerationStructure;
    typealias Motion = rt.NoMotion;
}

struct Schema : rt.ITraceProgramSchema
{
    typealias TraceContext = TestTraceContext;
    typealias HitGroups = rt.EmptyHitGroupList;
    typealias MissShaders = rt.EmptyMissShaderList;
    typealias CallableShaders = rt.EmptyCallableShaderList;
}

param descriptor : rt.TraceProgramDescriptor<Schema>;

struct Bindings
{
    var descriptor : rt.TraceProgramDescriptor<Schema>;
}
param bindings : ParameterBlock<Bindings>;

func identity<T>(value : T) -> T
{
    return value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    // Opaque means the descriptor has no source-visible representation or public constructor. It
    // remains a value handle, so ordinary generic code may copy one supplied by host binding.
    var copy : rt.TraceProgramDescriptor<Schema> = identity(descriptor);
    copy = identity(bindings.descriptor);
}
