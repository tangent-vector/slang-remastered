//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry main -stage intersection
//   Motion rays not supported on HLSL impl currently, so disable with NOMOTION define:

// SPIRV-NOT: OpCapability RayQueryKHR
// SPIRV-DAG: OpCapability RayTracingKHR
// SPIRV-DAG: OpExtension "SPV_KHR_ray_tracing"

// SPIRV: OpEntryPoint

// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn WorldRayOrigin{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn WorldRayDirection{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn LaunchId{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn LaunchSize{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn RayTmin{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn RayTmax{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn IncomingRayFlags{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn InstanceId
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn InstanceCustomIndex{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn RayGeometryIndexKHR
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn PrimitiveId
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn ObjectRayOrigin{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn ObjectRayDirection{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn ObjectToWorld{{NV|KHR}}
// SPIRV-DAG: OpDecorate %{{.*}} BuiltIn WorldToObject{{NV|KHR}}

// SPIRV-DAG: OpTypePointer HitAttribute{{NV|KHR}}
// SPIRV-DAG: OpVariable %{{.*}} HitAttribute{{NV|KHR}}

// SPIRV: OpReportIntersectionKHR

// DXIL: main

// DXIL: call float @dx.op.worldRayOrigin.f32
// DXIL: call float @dx.op.worldRayDirection.f32

// DXIL: call i32 @dx.op.dispatchRaysIndex.i32
// DXIL: call i32 @dx.op.dispatchRaysDimensions.i32

// DXIL: call float @dx.op.rayTMin.f32
// DXIL: call float @dx.op.rayTCurrent.f32
// DXIL: call i32 @dx.op.rayFlags.i32

// DXIL: call i32 @dx.op.instanceIndex.i32
// DXIL: call i32 @dx.op.instanceID.i32
// DXIL: call i32 @dx.op.geometryIndex.i32
// DXIL: call i32 @dx.op.primitiveIndex.i32
// DXIL: call float @dx.op.objectRayOrigin.f32
// DXIL: call float @dx.op.objectRayDirection.f32
// DXIL: call float @dx.op.objectToWorld.f32
// DXIL: call float @dx.op.worldToObject.f32

// DXIL: call i1 @dx.op.reportHit.struct.MyAttributes_0

func CheckRayDispatchValues() -> float // all
{
    var val : float = 0.0f;

    var ri : uint3 = DispatchRaysIndex();
    var rd : uint3 = DispatchRaysDimensions();

    val += float(ri.x); val += float(ri.y); val += float(ri.z);
    val += float(rd.x); val += float(rd.y); val += float(rd.z);

    return val;
}

func CheckRaySystemValues() -> float // chit/anyhit/intersection
{
    var val : float = 0.0f;

    var wro : float3 = WorldRayOrigin();
    val += wro.x; val += wro.y; val += wro.z;

    var wrd : float3 = WorldRayDirection();
    val += wrd.x; val += wrd.y; val += wrd.z;

    var rayTMin : float = RayTMin();
    val += rayTMin;

    var rayTCurrent : float = RayTCurrent();
    val += rayTCurrent;

    var rayFlags : uint = RayFlags();
    switch (rayFlags)
    {
        case RAY_FLAG_NONE:
        case RAY_FLAG_FORCE_OPAQUE:
        case RAY_FLAG_FORCE_NON_OPAQUE:
        case RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH:
        case RAY_FLAG_SKIP_CLOSEST_HIT_SHADER:
        case RAY_FLAG_CULL_BACK_FACING_TRIANGLES:
        case RAY_FLAG_CULL_FRONT_FACING_TRIANGLES:
        case RAY_FLAG_CULL_OPAQUE:
        case RAY_FLAG_CULL_NON_OPAQUE:
        case RAY_FLAG_SKIP_TRIANGLES:
        case RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES:
            val += 1.0f;
            break;

        default:
            break;
    }

    return val;
}

func CheckObjectSpaceSystemValues() -> float
{
    var val : float = 0.0f;

    val += InstanceIndex();
    val += InstanceID();
    val += GeometryIndex();
    val += PrimitiveIndex();

    var oro : float3 = ObjectRayOrigin();
    val += oro.x; val += oro.y; val += oro.z;

    var ord : float3 = ObjectRayDirection();
    val += ord.x; val += ord.y; val += ord.z;

    var f3x4 : float3x4 = ObjectToWorld3x4();
    val += f3x4._11; val += f3x4._12; val += f3x4._13; val += f3x4._14;
    val += f3x4._21; val += f3x4._22; val += f3x4._23; val += f3x4._24;
    val += f3x4._31; val += f3x4._32; val += f3x4._33; val += f3x4._34;

    var f4x3 : float4x3 = ObjectToWorld4x3();
    val += f4x3._11; val += f4x3._12; val += f4x3._13;
    val += f4x3._21; val += f4x3._22; val += f4x3._23;
    val += f4x3._31; val += f4x3._32; val += f4x3._33;
    val += f4x3._41; val += f4x3._42; val += f4x3._43;

    f3x4 = WorldToObject3x4();
    val += f3x4._11; val += f3x4._12; val += f3x4._13; val += f3x4._14;
    val += f3x4._21; val += f3x4._22; val += f3x4._23; val += f3x4._24;
    val += f3x4._31; val += f3x4._32; val += f3x4._33; val += f3x4._34;

    f4x3 = WorldToObject4x3();
    val += f4x3._11; val += f4x3._12; val += f4x3._13;
    val += f4x3._21; val += f4x3._22; val += f4x3._23;
    val += f4x3._31; val += f4x3._32; val += f4x3._33;
    val += f4x3._41; val += f4x3._42; val += f4x3._43;

    return val;
}

func CheckSysValueIntrinsics() -> float
{
    var val : float = 0.0f;

    val += CheckRayDispatchValues();
    val += CheckRaySystemValues();
    val += CheckObjectSpaceSystemValues();

    return val;
}

struct MyAttributes
{
    var attr : float;
}

[shader("intersection")]
entry_point main()
{
    var val : float = 0.0f;
    var IDs : MyAttributes;

    var center : float3 = float3( 0.0f, 0.0f, 1.0f );
    var radius : float = 5.0f;

    var oc : float3 = WorldRayOrigin() - center;
    var a : float = dot(WorldRayDirection(), WorldRayDirection());
    var b : float = dot(oc, WorldRayDirection());
    var c : float = dot(oc, oc) - radius * radius;
    var discriminant : float = b * b - a * c;

    val += CheckSysValueIntrinsics();

    if (discriminant >= 0.0f)
    {
        val += discriminant;

        var t1 : float = (-b - sqrt(discriminant)) / a;
        var t2 : float = (-b + sqrt(discriminant)) / a;

        var rayTMin : float = RayTMin();
        var rayTMax : float = RayTCurrent();
        if ((rayTMin <= t1 && t1 < rayTMax) || (rayTMin <= t2 && t2 < rayTMax))
        {
            IDs.attr = val;
            ReportHit( (rayTMin <= t1 && t1 < rayTMax) ? t1 : t2, 0, IDs );
        }
    }
}
