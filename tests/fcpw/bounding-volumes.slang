implementing fcpw;
include ray;
include math_constants;

public struct BoundingSphere
{
    public var c : float3; // sphere center
    public var r2 : float; // sphere squared radius

    // constructor
    public init(c_ : float3, r2_ : float)
    {
        c = c_;
        r2 = r2_;
    }
}

public struct BoundingBox
{
    public var pMin : float3; // aabb min position
    public var pMax : float3; // aabb max position

    // constructor
    public init(pMin_ : float3, pMax_ : float3)
    {
        pMin = pMin_;
        pMax = pMax_;
    }

    // checks whether box is valid
    public func isValid() -> bool
    {
        return all(pMin <= pMax);
    }

    // returns box centroid
    public func getCentroid() -> float3
    {
        return 0.5 * (pMin + pMax);
    }

    // checks for overlap with sphere
    public func overlap(s : BoundingSphere, d2Min : out float, d2Max : out float) -> bool
    {
        var u : float3 = pMin - s.c;
        var v : float3 = s.c - pMax;
        var a : float3 = max(max(u, v), float3(0.0, 0.0, 0.0));
        var b : float3 = min(u, v);
        d2Min = dot(a, a);
        d2Max = dot(b, b);

        return d2Min <= s.r2;
    }

    // checks for overlap with sphere
    public func overlap(s : BoundingSphere, d2Min : out float) -> bool
    {
        var u : float3 = pMin - s.c;
        var v : float3 = s.c - pMax;
        var a : float3 = max(max(u, v), float3(0.0, 0.0, 0.0));
        d2Min = dot(a, a);

        return d2Min <= s.r2;
    }

    // intersects box with ray
    public func intersect(r : Ray, tMin : out float, tMax : out float) -> bool
    {
        // slab test for ray box intersection
        // source: http://www.jcgt.org/published/0007/03/04/paper-lowres.pdf
        var t0 : float3 = (pMin - r.o) * r.dInv;
        var t1 : float3 = (pMax - r.o) * r.dInv;
        var tNear : float3 = min(t0, t1);
        var tFar : float3 = max(t0, t1);

        var tNearMax : float = max(0.0, max(tNear.x, max(tNear.y, tNear.z)));
        var tFarMin : float = min(r.tMax, min(tFar.x, min(tFar.y, tFar.z)));
        if (tNearMax > tFarMin)
        {
            tMin = FLT_MAX;
            tMax = FLT_MAX;
            return false;
        }

        tMin = tNearMax;
        tMax = tFarMin;
        return true;
    }
}

public func mergeBoundingBoxes(boxA : BoundingBox, boxB : BoundingBox) -> BoundingBox
{
    var box : BoundingBox;
    box.pMin = min(boxA.pMin, boxB.pMin);
    box.pMax = max(boxA.pMax, boxB.pMax);

    return box;
}

public func inRange(val : float, low : float, high : float) -> bool
{
    return val >= low && val <= high;
}

public func computeOrthonormalBasis(n : float3, b1 : out float3, b2 : out float3)
{
    // source: https://graphics.pixar.com/library/OrthonormalB/paper.pdf
    var sign : float = n.z >= 0.0 ? 1.0 : -1.0;
    var a : float = -1.0 / (sign + n.z);
    var b : float = n.x * n.y * a;

    b1 = float3(1.0 + sign * n.x * n.x * a, sign * b, -sign * n.x);
    b2 = float3(b, sign + n.y * n.y * a, -n.y);
}

public func projectToPlane(n : float3, e : float3) -> float
{
    // compute orthonormal basis
    var b1 : float3; var b2 : float3;
    computeOrthonormalBasis(n, b1, b2);

    // compute maximal projection radius
    var r1 : float = dot(e, abs(b1));
    var r2 : float = dot(e, abs(b2));
    return sqrt(r1 * r1 + r2 * r2);
}

public struct BoundingCone
{
    public var axis : float3;     // cone axis
    public var halfAngle : float; // cone half angle
    public var radius : float;    // cone radius

    // constructors
    public init()
    {
        axis = float3(0.0, 0.0, 0.0);
        halfAngle = M_PI;
        radius = 0.0;
    }
    public init(axis_ : float3, halfAngle_ : float, radius_ : float)
    {
        axis = axis_;
        halfAngle = halfAngle_;
        radius = radius_;
    }

    // checks whether cone is valid
    public func isValid() -> bool
    {
        return halfAngle >= 0.0;
    }

    // check for overlap between this cone and the "view" cone defined by the given
    // point o and bounding box b; the two cones overlap when there exist two vectors,
    // one in each cone, that are orthogonal to each other.
    public func overlap(o : float3, b : BoundingBox, distToBox : float,
                        minAngleRange : out float, maxAngleRange : out float) -> bool
    {
        // initialize angle bounds
        minAngleRange = 0.0f;
        maxAngleRange = M_PI_2;

        // there's overlap if this cone's halfAngle is greater than 90 degrees, or
        // if the box contains the view cone origin (since the view cone is invalid)
        if (halfAngle >= M_PI_2 || distToBox < FLT_EPSILON)
        {
            return true;
        }

        // compute the view cone axis
        var c : float3 = b.getCentroid();
        var viewConeAxis : float3 = c - o;
        var l : float = length(viewConeAxis);
        viewConeAxis /= l;

        // check for overlap between the view cone axis and this cone
        var dAxisAngle : float = acos(max(-1.0, min(1.0, dot(axis, viewConeAxis)))); // [0, 180]
        if (inRange(M_PI_2, dAxisAngle - halfAngle, dAxisAngle + halfAngle))
        {
            return true;
        }

        // check if the view cone origin lies outside this cone's bounding sphere;
        // if it does, compute the view cone halfAngle and check for overlap
        if (l > radius)
        {
            var viewConeHalfAngle : float = asin(radius / l);
            var halfAngleSum : float = halfAngle + viewConeHalfAngle;
            minAngleRange = dAxisAngle - halfAngleSum;
            maxAngleRange = dAxisAngle + halfAngleSum;
            return halfAngleSum >= M_PI_2 ? true : inRange(M_PI_2, minAngleRange, maxAngleRange);
        }

        // the view cone origin lies inside the box's bounding sphere, so check if
        // the plane defined by the view cone axis intersects the box; if it does, then
        // there's overlap since the view cone has a halfAngle greater than 90 degrees
        var e : float3 = b.pMax - c;
        var d : float = dot(e, abs(viewConeAxis)); // max projection length onto axis
        var s : float = l - d;
        if (s <= 0.0)
        {
            return true;
        }

        // compute the view cone halfAngle by projecting the max extents of the box
        // onto the plane, and check for overlap
        d = projectToPlane(viewConeAxis, e);
        var viewConeHalfAngle : float = atan2(d, s);
        var halfAngleSum : float = halfAngle + viewConeHalfAngle;
        minAngleRange = dAxisAngle - halfAngleSum;
        maxAngleRange = dAxisAngle + halfAngleSum;
        return halfAngleSum >= M_PI_2 ? true : inRange(M_PI_2, minAngleRange, maxAngleRange);
    }
}

public func rotate(u : float3, v : float3, theta : float) -> float3
{
    var cosTheta : float = cos(theta);
    var sinTheta : float = sin(theta);
    var w : float3 = length(cross(u, v));
    var oneMinusCosThetaW : float3 = (1.0 - cosTheta) * w;

    var R : float3x3;
    R[0][0] = cosTheta + oneMinusCosThetaW[0] * w[0];
    R[0][1] = oneMinusCosThetaW[1] * w[0] - sinTheta * w[2];
    R[0][2] = oneMinusCosThetaW[2] * w[0] + sinTheta * w[1];
    R[1][0] = oneMinusCosThetaW[0] * w[1] + sinTheta * w[2];
    R[1][1] = cosTheta + oneMinusCosThetaW[1] * w[1];
    R[1][2] = oneMinusCosThetaW[2] * w[1] - sinTheta * w[0];
    R[2][0] = oneMinusCosThetaW[0] * w[2] - sinTheta * w[1];
    R[2][1] = oneMinusCosThetaW[1] * w[2] + sinTheta * w[0];
    R[2][2] = cosTheta + oneMinusCosThetaW[2] * w[2];

    return mul(R, u);
}

public func mergeBoundingCones(coneA : BoundingCone, coneB : BoundingCone,
                                       originA : float3, originB : float3,
                                       newOrigin : float3) -> BoundingCone
{
    var cone : BoundingCone;
    if (coneA.isValid() && coneB.isValid())
    {
        var axisA : float3 = coneA.axis;
        var axisB : float3 = coneB.axis;
        var halfAngleA : float = coneA.halfAngle;
        var halfAngleB : float = coneB.halfAngle;
        var dOriginA : float3 = newOrigin - originA;
        var dOriginB : float3 = newOrigin - originB;
        cone.radius = sqrt(max(coneA.radius * coneA.radius + dot(dOriginA, dOriginA),
                               coneB.radius * coneB.radius + dot(dOriginB, dOriginB)));

        if (halfAngleB > halfAngleA)
        {
            var tmpAxis : float3 = axisA;
            axisA = axisB;
            axisB = tmpAxis;

            var tmpHalfAngle : float = halfAngleA;
            halfAngleA = halfAngleB;
            halfAngleB = tmpHalfAngle;
        }

        var theta : float = acos(max(-1.0, min(1.0, dot(axisA, axisB))));
        if (min(theta + halfAngleB, M_PI) <= halfAngleA)
        {
            // right cone is completely inside left cone
            cone.axis = axisA;
            cone.halfAngle = halfAngleA;
            return cone;
        }

        // merge cones by first computing the spread angle of the cone to cover both cones
        var oTheta : float = (halfAngleA + theta + halfAngleB) / 2.0;
        if (oTheta >= M_PI)
        {
            cone.axis = axisA;
            return cone;
        }

        var rTheta : float = oTheta - halfAngleA;
        cone.axis = rotate(axisA, axisB, rTheta);
        cone.halfAngle = oTheta;
    }
    else if (coneA.isValid())
    {
        cone = coneA;
    }
    else if (coneB.isValid())
    {
        cone = coneB;
    }
    else
    {
        cone.halfAngle = -M_PI;
    }

    return cone;
}
