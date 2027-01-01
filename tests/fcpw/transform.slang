implementing fcpw;
include ray;
include math_constants;
include interaction;
include bounding_volumes;

public func extractLinearTransform(t : float3x4) -> float3x3
{
    return float3x3(t[0].xyz, t[1].xyz, t[2].xyz);
}

public func extractTranslation(t : float3x4) -> float3
{
    return float3(t[0][3], t[1][3], t[2][3]);
}

public func transformPoint(t : float3x4, p : float3) -> float3
{
    return mul(t, float4(p, 1.0)).xyz;
}

public func transformRay(t : float3x4, r : Ray) -> Ray
{
    var o : float3 = transformPoint(t, r.o);
    var d : float3 = transformPoint(t, r.o + r.d * (r.tMax < FLT_MAX ? r.tMax : 1.0)) - o;
    var dNorm : float = length(d);

    return Ray(o, d / dNorm, r.tMax < FLT_MAX ? dNorm : FLT_MAX);
}

public func transformSphere(t : float3x4, s : BoundingSphere) -> BoundingSphere
{
    var c : float3 = transformPoint(t, s.c);
    var r2 : float = FLT_MAX;
    if (s.r2 < FLT_MAX)
    {
        var d : float3 = transformPoint(t, s.c + float3(sqrt(s.r2), 0.0, 0.0)) - c;
        r2 = dot(d, d);
    }

    return BoundingSphere(c, r2);
}

public func transformInteraction(t : float3x4, tInv : float3x4, x : float3,
                                 overwriteDistance : bool, i : inout Interaction)
{
    var p : float3 = transformPoint(t, i.p);
    var n : float3 = normalize(mul(transpose(extractLinearTransform(tInv)), i.n));

    i.p = p;
    i.n = n;
    if (overwriteDistance)
    {
        i.d = length(p - x);
    }
}
