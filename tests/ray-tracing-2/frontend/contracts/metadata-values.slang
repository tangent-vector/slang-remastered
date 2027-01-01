//TEST:SIMPLE: -experimental-feature -ignore-capabilities -no-codegen

import slang.raytracing.portable;

struct TestPayload {}
struct TestRecord {}

struct TestTraceContext : rt.ITraceContext
{
    typealias AccelerationStructure = rt.AccelerationStructure;
    typealias Motion = rt.NoMotion;
}

struct TestHitContext : rt.IHitContext
{
    typealias TraceContext = TestTraceContext;
    typealias Payload = TestPayload;
    typealias Primitive = rt.TrianglePrimitive;
    typealias Record = TestRecord;
}

struct TestClosestHit : rt.IClosestHitShader
{
    typealias Context = TestHitContext;
    static func invoke(input : rt.ClosestHitInput<TestHitContext>) {}
}

struct TestHitGroup : rt.IHitGroup
{
    typealias Context = TestHitContext;
    typealias ClosestHit = TestClosestHit;
    typealias AnyHit = rt.NoAnyHit<TestHitContext>;
    typealias Intersection = rt.NoIntersection<TestHitContext>;
}

struct TestSchema : rt.ITraceProgramSchema
{
    typealias TraceContext = TestTraceContext;
    typealias HitGroups = rt.HitGroupList<TestHitGroup>;
    typealias MissShaders = rt.EmptyMissShaderList;
    typealias CallableShaders = rt.EmptyCallableShaderList;
}

struct Box<T>
{
    var value : T;
}

// Associated types do not create instance fields. Schema/list/group values can be copied,
// returned, nested in ordinary containers, and consumed through ordinary generic constraints.
func copyValue<T>(value : T) -> T { return value; }

func copySchema(schema : TestSchema) -> TestSchema { return copyValue(schema); }

func acceptMetadataValues(
    group : TestHitGroup,
    hitGroups : rt.HitGroupList<TestHitGroup>,
    missShaders : rt.EmptyMissShaderList,
    callableShaders : rt.EmptyCallableShaderList,
    schema : TestSchema,
    nestedGroup : Box<Box<TestHitGroup>>,
    schemaInterface : rt.ITraceProgramSchema)
{
    var constructedSchema : TestSchema = TestSchema();
    var constructedGroup : Box<Box<TestHitGroup>> = Box<Box<TestHitGroup>>();
    copySchema(constructedSchema);
    copyValue(constructedGroup);
    copyValue(group);
    copyValue(hitGroups);
    copyValue(missShaders);
    copyValue(callableShaders);
    copyValue(schemaInterface);
}
