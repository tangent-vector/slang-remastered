implementing fcpw;
include ray;
include math_constants;
include interaction;
include bounding_volumes;

public interface IPrimitive
{
    // returns the bounding box of the primitive
    func getBoundingBox() -> BoundingBox;

    // returns the centroid of the primitive
    func getCentroid() -> float3;

    // returns the normal of the primitive
    func getNormal() -> float3;

    // returns the surface area of the primitive
    func getSurfaceArea() -> float;

    // intersects primitive with ray
    func intersect(r : Ray, checkForOcclusion : bool, i : inout Interaction) -> bool;

    // intersects primitive with sphere
    func intersect(s : BoundingSphere, i : inout Interaction) -> bool;

    // finds closest point on primitive from sphere center
    func findClosestPoint(s : BoundingSphere, i : inout Interaction) -> bool;

    // samples point on primitive and returns sampling pdf
    func samplePoint(randNums : float2, uv : out float2, p : out float3, n : out float3) -> float;

    // returns the index of the primitive
    func getIndex() -> uint;
}

public func intersectLineSegment(pa : float3, pb : float3,
                                 ro : float3, rd : float3, rtMax : float, checkForOcclusion : bool,
                                 p : inout float3, n : inout float3, uv : inout float2, d : inout float) -> bool
{
    var u : float3 = pa - ro;
    var v : float3 = pb - pa;

    // return if line segment and ray are parallel
    var dv : float = cross(rd, v)[2];
    if (abs(dv) <= FLT_EPSILON)
    {
        return false;
    }

    // solve ro + t*rd = pa + s*(pb - pa) for t >= 0 && 0 <= s <= 1
    // s = (u x rd)/(rd x v)
    var ud : float = cross(u, rd)[2];
    var s : float = ud / dv;

    if (s >= 0.0 && s <= 1.0)
    {
        // t = (u x v)/(rd x v)
        var t : float = cross(u, v)[2] / dv;

        if (t >= 0.0 && t <= rtMax)
        {
            if (checkForOcclusion)
            {
                return true;
            }

            p = pa + s * v;
            n = normalize(float3(v[1], -v[0], 0.0));
            uv = float2(s, 0.0);
            d = t;
            return true;
        }
    }

    return false;
}

public func findClosestPointLineSegment(pa : float3, pb : float3, x : float3, p : out float3, t : out float) -> float
{
    var u : float3 = pb - pa;
    var v : float3 = x - pa;

    var c1 : float = dot(u, v);
    if (c1 <= 0.0)
    {
        t = 0.0;
        p = pa;
        return length(x - p);
    }

    var c2 : float = dot(u, u);
    if (c2 <= c1)
    {
        t = 1.0;
        p = pb;
        return length(x - p);
    }

    t = c1 / c2;
    p = pa + u * t;
    return length(x - p);
}

public struct LineSegment : IPrimitive
{
    public var pa : float3;
    public var pb : float3;
    public var index : uint;

    // returns the bounding box of the primitive
    public func getBoundingBox() -> BoundingBox
    {
        var epsilon : float3 = float3(FLT_EPSILON, FLT_EPSILON, 0.0);
        return BoundingBox(min(pa, pb) - epsilon, max(pa, pb) + epsilon);
    }

    // returns the centroid of the primitive
    public func getCentroid() -> float3
    {
        return 0.5 * (pa + pb);
    }

    // returns the normal of the primitive
    public func getNormal() -> float3
    {
        var s : float3 = pb - pa;
        var n : float3 = float3(s.y, -s.x, 0.0);

        return normalize(n);
    }

    // returns the surface area of the primitive
    public func getSurfaceArea() -> float
    {
        return length(pb - pa);
    }

    // intersects primitive with ray
    // NOTE: specialized to 2D (z coordinate == 0)
    public func intersect(r : Ray, checkForOcclusion : bool, i : inout Interaction) -> bool
    {
        var didIntersect : bool = intersectLineSegment(pa, pb, r.o, r.d, r.tMax, checkForOcclusion, i.p, i.n, i.uv, i.d);
        if (didIntersect)
        {
            i.index = index;
            return true;
        }

        return false;
    }

    // intersects primitive with sphere
    public func intersect(s : BoundingSphere, i : inout Interaction) -> bool
    {
        var d : float = findClosestPointLineSegment(pa, pb, s.c, i.p, i.uv[0]);
        if (d * d <= s.r2)
        {
            i.d = getSurfaceArea();
            i.index = index;
            return true;
        }

        return false;
    }

    // finds closest point on primitive from sphere center
    public func findClosestPoint(s : BoundingSphere, i : inout Interaction) -> bool
    {
        var d : float = findClosestPointLineSegment(pa, pb, s.c, i.p, i.uv[0]);
        if (d * d <= s.r2)
        {
            i.uv[1] = 0.0;
            i.d = d;
            i.index = index;
            return true;
        }

        return false;
    }

    // samples point on primitive and returns sampling pdf
    public func samplePoint(randNums : float2, uv : out float2, p : out float3, n : out float3) -> float
    {
        var s : float3 = pb - pa;
        var area : float = length(s);
        var u : float = randNums[0];
        uv = float2(u, 0.0);
        p = pa + u * s;
        n = float3(s[1], -s[0], 0.0) / area;

        return 1.0 / area;
    }

    // returns the index of the primitive
    public func getIndex() -> uint
    {
        return index;
    }
}

public func intersectTriangle(pa : float3, pb : float3, pc : float3,
                              ro : float3, rd : float3, rtMax : float, checkForOcclusion : bool,
                              p : inout float3, n : inout float3, uv : inout float2, d : inout float) -> bool
{
    // Möller–Trumbore intersection algorithm
    var v1 : float3 = pb - pa;
    var v2 : float3 = pc - pa;
    var q : float3 = cross(rd, v2);
    var det : float = dot(v1, q);

    // ray and triangle are parallel if det is close to 0
    if (abs(det) <= FLT_EPSILON)
    {
        return false;
    }
    var invDet : float = 1.0 / det;

    var r : float3 = ro - pa;
    var v : float = dot(r, q) * invDet;
    if (v < 0.0 || v > 1.0)
    {
        return false;
    }

    var s : float3 = cross(r, v1);
    var w : float = dot(rd, s) * invDet;
    if (w < 0.0 || v + w > 1.0)
    {
        return false;
    }

    var t : float = dot(v2, s) * invDet;
    if (t >= 0.0 && t <= rtMax)
    {
        if (checkForOcclusion)
        {
            return true;
        }

        p = pa + v1 * v + v2 * w;
        n = normalize(cross(v1, v2));
        uv = float2(1.0 - v - w, v);
        d = t;
        return true;
    }

    return false;
}

public func findClosestPointTriangle(pa : float3, pb : float3, pc : float3, x : float3, p : out float3, t : out float2) -> float
{
    // source: real time collision detection
    // check if x in vertex region outside pa
    var ab : float3 = pb - pa;
    var ac : float3 = pc - pa;
    var ax : float3 = x - pa;
    var d1 : float = dot(ab, ax);
    var d2 : float = dot(ac, ax);
    if (d1 <= 0.0 && d2 <= 0.0)
    {
        // barycentric coordinates (1, 0, 0)
        t = float2(1.0, 0.0);
        p = pa;
        return length(x - p);
    }

    // check if x in vertex region outside pb
    var bx : float3 = x - pb;
    var d3 : float = dot(ab, bx);
    var d4 : float = dot(ac, bx);
    if (d3 >= 0.0 && d4 <= d3)
    {
        // barycentric coordinates (0, 1, 0)
        t = float2(0.0, 1.0);
        p = pb;
        return length(x - p);
    }

    // check if x in vertex region outside pc
    var cx : float3 = x - pc;
    var d5 : float = dot(ab, cx);
    var d6 : float = dot(ac, cx);
    if (d6 >= 0.0 && d5 <= d6)
    {
        // barycentric coordinates (0, 0, 1)
        t = float2(0.0, 0.0);
        p = pc;
        return length(x - p);
    }

    // check if x in edge region of ab, if so return projection of x onto ab
    var vc : float = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0)
    {
        // barycentric coordinates (1 - v, v, 0)
        var v : float = d1 / (d1 - d3);
        t = float2(1.0 - v, v);
        p = pa + ab * v;
        return length(x - p);
    }

    // check if x in edge region of ac, if so return projection of x onto ac
    var vb : float = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0)
    {
        // barycentric coordinates (1 - w, 0, w)
        var w : float = d2 / (d2 - d6);
        t = float2(1.0 - w, 0.0);
        p = pa + ac * w;
        return length(x - p);
    }

    // check if x in edge region of bc, if so return projection of x onto bc
    var va : float = d3 * d6 - d5 * d4;
    if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0)
    {
        // barycentric coordinates (0, 1 - w, w)
        var w : float = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        t = float2(0.0, 1.0 - w);
        p = pb + (pc - pb) * w;
        return length(x - p);
    }

    // x inside face region. Compute p through its barycentric coordinates (u, v, w)
    var denom : float = 1.0 / (va + vb + vc);
    var v : float = vb * denom;
    var w : float = vc * denom;
    t = float2(1.0 - v - w, v);
    p = pa + ab * v + ac * w; //= u*a + v*b + w*c, u = va*denom = 1.0f - v - w
    return length(x - p);
}

public struct Triangle : IPrimitive
{
    public var pa : float3;
    public var pb : float3;
    public var pc : float3;
    public var index : uint;

    // returns the bounding box of the primitive
    public func getBoundingBox() -> BoundingBox
    {
        var epsilon : float3 = float3(FLT_EPSILON, FLT_EPSILON, FLT_EPSILON);
        return BoundingBox(min(min(pa, pb), pc) - epsilon, max(max(pa, pb), pc) + epsilon);
    }

    // returns the centroid of the primitive
    public func getCentroid() -> float3
    {
        return (pa + pb + pc) / 3.0;
    }

    // returns the surface area of the primitive
    public func getSurfaceArea() -> float
    {
        return 0.5 * length(cross(pb - pa, pc - pa));
    }

    // returns the normal of the primitive
    public func getNormal() -> float3
    {
        var n : float3 = cross(pb - pa, pc - pa);

        return normalize(n);
    }

    // intersects primitive with ray
    public func intersect(r : Ray, checkForOcclusion : bool, i : inout Interaction) -> bool
    {
        var didIntersect : bool = intersectTriangle(pa, pb, pc, r.o, r.d, r.tMax, checkForOcclusion, i.p, i.n, i.uv, i.d);
        if (didIntersect)
        {
            i.index = index;
            return true;
        }

        return false;
    }

    // intersects primitive with sphere
    public func intersect(s : BoundingSphere, i : inout Interaction) -> bool
    {
        var d : float = findClosestPointTriangle(pa, pb, pc, s.c, i.p, i.uv);
        if (d * d <= s.r2)
        {
            i.d = getSurfaceArea();
            i.index = index;
            return true;
        }

        return false;
    }

    // finds closest point on primitive from sphere center
    public func findClosestPoint(s : BoundingSphere, i : inout Interaction) -> bool
    {
        var d : float = findClosestPointTriangle(pa, pb, pc, s.c, i.p, i.uv);
        if (d * d <= s.r2)
        {
            i.d = d;
            i.index = index;
            return true;
        }

        return false;
    }

    // samples point on primitive and returns sampling pdf
    public func samplePoint(randNums : float2, uv : out float2, p : out float3, n : out float3) -> float
    {
        n = cross(pb - pa, pc - pa);
        var area : float = length(n);
        var u1 : float = sqrt(randNums[0]);
        var u2 : float = randNums[1];
        var u : float = 1.0 - u1;
        var v : float = u2 * u1;
        var w : float = 1.0 - u - v;
        uv = float2(u, v);
        p = pa * u + pb * v + pc * w;
        n /= area;

        return 2.0 / area;
    }

    // returns the index of the primitive
    public func getIndex() -> uint
    {
        return index;
    }
}

public interface ISilhouette
{
    // returns the centroid of the silhouette
    func getCentroid() -> float3;

    // returns whether silhouette has two adjacent faces
    func hasTwoAdjacentFaces() -> bool;

    // returns normal of adjacent face
    func getNormal(fIndex : uint) -> float3;

    // finds closest silhouette point on primitive from sphere center
    func findClosestSilhouettePoint(s : BoundingSphere, flipNormalOrientation : bool,
                                    squaredMinRadius : float, precision : float,
                                    i : inout Interaction) -> bool;

    // returns the index of the silhouette
    func getIndex() -> uint;
}

public struct NoSilhouette : ISilhouette
{
    public var index : uint;

    // returns the centroid of the silhouette
    public func getCentroid() -> float3
    {
        return float3(0.0, 0.0, 0.0);
    }

    // returns whether silhouette has two adjacent faces
    public func hasTwoAdjacentFaces() -> bool
    {
        return false;
    }

    // returns normal of adjacent face
    public func getNormal(fIndex : uint) -> float3
    {
        return float3(0.0, 0.0, 0.0);
    }

    // finds closest silhouette point on primitive from sphere center
    public func findClosestSilhouettePoint(s : BoundingSphere, flipNormalOrientation : bool,
                                           squaredMinRadius : float, precision : float,
                                           i : inout Interaction) -> bool
    {
        return false;
    }

    // returns the index of the silhouette
    public func getIndex() -> uint
    {
        return UINT_MAX;
    }
}

public func isSilhouetteVertex(n0 : float3, n1 : float3, viewDir : float3, d : float, flipNormalOrientation : bool, precision : float) -> bool
{
    var sign : float = flipNormalOrientation ? 1.0 : -1.0;

    // vertex is a silhouette point if it is concave and the query point lies on the vertex
    if (d <= precision)
    {
        var det : float = n0.x * n1.y - n1.x * n0.y;
        return sign * det > precision;
    }

    // vertex is a silhouette point if the query point lies on the halfplane
    // defined by an adjacent line segment and the other segment is backfacing
    var viewDirUnit : float3 = viewDir / d;
    var dot0 : float = dot(viewDirUnit, n0);
    var dot1 : float = dot(viewDirUnit, n1);

    var isZeroDot0 : bool = abs(dot0) <= precision;
    if (isZeroDot0)
    {
        return sign * dot1 > precision;
    }

    var isZeroDot1 : bool = abs(dot1) <= precision;
    if (isZeroDot1)
    {
        return sign * dot0 > precision;
    }

    // vertex is a silhouette point if an adjacent line segment is frontfacing
    // w.r.t. the query point and the other segment is backfacing
    return dot0 * dot1 < 0.0;
}

public struct Vertex : ISilhouette
{
    public var p : float3;
    public var n0 : float3;
    public var n1 : float3;
    public var index : uint;
    public var hasOneAdjacentFace : uint;

    // returns the centroid of the silhouette
    public func getCentroid() -> float3
    {
        return p;
    }

    // returns whether silhouette has two adjacent faces
    public func hasTwoAdjacentFaces() -> bool
    {
        return hasOneAdjacentFace == 0;
    }

    // returns normal of adjacent face
    public func getNormal(fIndex : uint) -> float3
    {
        if (fIndex == 0)
        {
            return n0;
        }

        return n1;
    }

    // finds closest silhouette point on primitive from sphere center
    public func findClosestSilhouettePoint(s : BoundingSphere, flipNormalOrientation : bool,
                                           squaredMinRadius : float, precision : float,
                                           i : inout Interaction) -> bool
    {
        if (squaredMinRadius >= s.r2)
        {
            return false;
        }

        // compute view direction
        var viewDir : float3 = s.c - p;
        var d : float = length(viewDir);
        if (d * d > s.r2)
        {
            return false;
        }

        // check if vertex is a silhouette point from view direction
        var process : bool = hasOneAdjacentFace == 1 ? true : false;
        if (!process)
        {
            process = isSilhouetteVertex(n0, n1, viewDir, d, flipNormalOrientation, precision);
        }

        if (process && d * d <= s.r2)
        {
            i.p = p;
            i.uv = float2(0.0, 0.0);
            i.d = d;
            i.index = index;
            return true;
        }

        return false;
    }

    // returns the index of the silhouette
    public func getIndex() -> uint
    {
        return index;
    }
}

public func isSilhouetteEdge(pa : float3, pb : float3, n0 : float3, n1 : float3, viewDir : float3,
                             d : float, flipNormalOrientation : bool, precision : float) -> bool
{
    var sign : float = flipNormalOrientation ? 1.0 : -1.0;

    // edge is a silhouette if it is concave and the query point lies on the edge
    if (d <= precision)
    {
        var edgeDir : float3 = normalize(pb - pa);
        var signedDihedralAngle : float = atan2(dot(edgeDir, cross(n0, n1)), dot(n0, n1));
        return sign * signedDihedralAngle > precision;
    }

    // edge is a silhouette if the query point lies on the halfplane defined
    // by an adjacent triangle and the other triangle is backfacing
    var viewDirUnit : float3 = viewDir / d;
    var dot0 : float = dot(viewDirUnit, n0);
    var dot1 : float = dot(viewDirUnit, n1);

    var isZeroDot0 : bool = abs(dot0) <= precision;
    if (isZeroDot0)
    {
        return sign * dot1 > precision;
    }

    var isZeroDot1 : bool = abs(dot1) <= precision;
    if (isZeroDot1)
    {
        return sign * dot0 > precision;
    }

    // edge is a silhouette if an adjacent triangle is frontfacing w.r.t. the
    // query point and the other triangle is backfacing
    return dot0 * dot1 < 0.0;
}

public struct Edge : ISilhouette
{
    public var pa : float3;
    public var pb : float3;
    public var n0 : float3;
    public var n1 : float3;
    public var index : uint;
    public var hasOneAdjacentFace : uint;

    // returns the centroid of the silhouette
    public func getCentroid() -> float3
    {
        return 0.5 * (pa + pb);
    }

    // returns whether silhouette has two adjacent faces
    public func hasTwoAdjacentFaces() -> bool
    {
        return hasOneAdjacentFace == 0;
    }

    // returns normal of adjacent face
    public func getNormal(fIndex : uint) -> float3
    {
        if (fIndex == 0)
        {
            return n0;
        }

        return n1;
    }

    // finds closest silhouette point on primitive from sphere center
    public func findClosestSilhouettePoint(s : BoundingSphere, flipNormalOrientation : bool,
                                           squaredMinRadius : float, precision : float,
                                           i : inout Interaction) -> bool
    {
        if (squaredMinRadius >= s.r2)
        {
            return false;
        }

        // compute view direction
        var d : float = findClosestPointLineSegment(pa, pb, s.c, i.p, i.uv[0]);
        if (d * d > s.r2)
        {
            return false;
        }

        // check if edge is a silhouette from view direction
        var process : bool = hasOneAdjacentFace == 1 ? true : false;
        if (!process)
        {
            var viewDir : float3 = s.c - i.p;
            process = isSilhouetteEdge(pa, pb, n0, n1, viewDir, d, flipNormalOrientation, precision);
        }

        if (process && d * d <= s.r2)
        {
            i.uv[1] = 0.0;
            i.d = d;
            i.index = index;
            return true;
        }

        return false;
    }

    // returns the index of the silhouette
    public func getIndex() -> uint
    {
        return index;
    }
}
