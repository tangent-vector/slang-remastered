//TEST:SIMPLE: -experimental-feature -entry ClosestHit -stage closesthit -no-codegen
//TEST:SIMPLE: -experimental-feature -entry ClosestHit.invoke -stage closesthit -no-codegen
//TEST:SIMPLE: -experimental-feature -entry DefaultClosestHit -stage closesthit -no-codegen
//TEST:SIMPLE: -experimental-feature -entry DefaultClosestHit.invoke -stage closesthit -no-codegen

import slang.raytracing.portable;

param outputBuffer : RWStructuredBuffer<uint>;

struct TestPayload {}
struct TestRecord {}

struct TestTraceContext : rt.ITraceContext
{
    typealias AccelerationStructure = rt.AccelerationStructure;
    typealias Motion = rt.NoMotion;
}

struct HitContext : rt.IHitContext
{
    typealias TraceContext = TestTraceContext;
    typealias Payload = TestPayload;
    typealias Primitive = rt.TrianglePrimitive;
    typealias Record = TestRecord;
}

struct ClosestHit {}

extension ClosestHit : rt.IClosestHitShader
{
    typealias Context = HitContext;
    static func invoke(input : rt.ClosestHitInput<HitContext>)
    {
        outputBuffer[0] = 7;
    }
}

interface IDefaultClosestHit : rt.IClosestHitShader {}

// A generic extension can supply the checked implementation inherited by a concrete stage.
// Both selection names must retain that stage as the receiver of the member lookup.
extension<T : IDefaultClosestHit> T
{
    static func invoke(input : rt.ClosestHitInput<Context>) {}
}

struct DefaultClosestHit : IDefaultClosestHit
{
    typealias Context = HitContext;
}
