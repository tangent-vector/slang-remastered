//TEST:SIMPLE: -experimental-feature -entry ClosestHit -stage closesthit -no-codegen
//TEST:SIMPLE: -experimental-feature -entry AnyHit -stage anyhit -no-codegen
//TEST:SIMPLE: -experimental-feature -entry Intersection -stage intersection -no-codegen
//TEST:SIMPLE: -experimental-feature -entry Miss -stage miss -no-codegen
//TEST:SIMPLE: -experimental-feature -entry Callable -stage callable -no-codegen

import slang.raytracing.portable;

struct TestPayload {}
struct TestRecord {}
struct TestAttributes {}

struct TestTraceContext : rt.ITraceContext
{
    typealias AccelerationStructure = rt.AccelerationStructure;
    typealias Motion = rt.NoMotion;
}

struct HitContext : rt.IHitContext
{
    typealias TraceContext = TestTraceContext;
    typealias Payload = TestPayload;
    typealias Primitive = rt.BoundingBoxPrimitive<TestAttributes>;
    typealias Record = TestRecord;
}

struct MissContext : rt.IPayloadContext
{
    typealias TraceContext = TestTraceContext;
    typealias Payload = TestPayload;
    typealias Record = TestRecord;
}

struct CallableContext : rt.ICallableContext
{
    typealias TraceContext = TestTraceContext;
    typealias CallableData = uint;
    typealias Record = TestRecord;
}

struct ClosestHit : rt.IClosestHitShader
{
    typealias Context = HitContext;
    static func invoke(input : rt.ClosestHitInput<HitContext>) {}
}

struct AnyHit : rt.IAnyHitShader
{
    typealias Context = HitContext;
    static func invoke(input : rt.AnyHitInput<HitContext>) {}
}

struct Intersection : rt.IIntersectionShader
{
    typealias Context = HitContext;
    static func invoke(input : rt.IntersectionInput<HitContext>) {}
}

struct Miss : rt.IMissShader
{
    typealias Context = MissContext;
    static func invoke(input : rt.MissInput<MissContext>) {}
}

struct Callable : rt.ICallableShader
{
    typealias Context = CallableContext;
    static func invoke(input : rt.CallableInput<CallableContext>) {}
}
