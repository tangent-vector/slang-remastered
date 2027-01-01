implementing fcpw;
include ray;
include interaction;
include bounding_volumes;
include transform;

public interface IBranchTraversalWeight
{
    // computes the traversal weight for a given squared distance
    func compute(r2 : float) -> float;
}

public struct ConstantBranchTraversalWeight : IBranchTraversalWeight
{
    // computes the traversal weight for a given squared distance
    public func compute(r2 : float) -> float
    {
        return 1.0;
    }
}

public interface IAggregate
{
    // updates the bounding volume of an aggregate node
    [mutating]
    func refit(nodeIndex : uint);

    // intersects aggregate geometry with ray
    func intersect(r : inout Ray, checkForOcclusion : bool, i : inout Interaction) -> bool;

    // intersects aggregate geometry with sphere
    func intersect<T : IBranchTraversalWeight>(s : BoundingSphere, randNums : float3,
                                               branchTraversalWeight : T,
                                               i : inout Interaction) -> bool;

    // finds closest point on aggregate geometry from sphere center
    func findClosestPoint(s : inout BoundingSphere, i : inout Interaction,
                          recordNormal : bool = false) -> bool;

    // finds closest silhouette point on aggregate geometry from sphere center
    func findClosestSilhouettePoint(s : inout BoundingSphere, flipNormalOrientation : bool,
                                    squaredMinRadius : float, precision : float,
                                    i : inout Interaction) -> bool;
}

public struct TransformedAggregate<A : IAggregate> : IAggregate
{
    public var aggregate : A;
    public var t : float3x4;
    public var tInv : float3x4;

    // updates the bounding volume of an aggregate node
    // NOTE: refitting of transformed aggregates is currently quite inefficient, since the
    // shared aggregate is refit every time this function is called
    [mutating]
    public func refit(nodeIndex : uint)
    {
        aggregate.refit(nodeIndex);
    }

    // intersects aggregate geometry with ray
    public func intersect(r : inout Ray, checkForOcclusion : bool, i : inout Interaction) -> bool
    {
        // apply inverse transform to ray
        var rInv : Ray = transformRay(tInv, r);

        // intersect
        var didIntersect : bool = aggregate.intersect(rInv, checkForOcclusion, i);

        // apply transform to ray and interaction
        r.tMax = transformRay(t, rInv).tMax;
        if (didIntersect)
        {
            transformInteraction(t, tInv, r.o, true, i);
            return true;
        }

        return false;
    }

    // intersects aggregate geometry with sphere
    public func intersect<T : IBranchTraversalWeight>(s : BoundingSphere, randNums : float3,
                                                      branchTraversalWeight : T,
                                                      i : inout Interaction) -> bool
    {
        // apply inverse transform to sphere
        var sInv : BoundingSphere = transformSphere(tInv, s);

        // intersect
        var didIntersect : bool = aggregate.intersect(sInv, randNums, branchTraversalWeight, i);

        // apply transform to interaction
        if (didIntersect)
        {
            transformInteraction(t, tInv, s.c, false, i);
            return true;
        }

        return false;
    }

    // finds closest point on aggregate geometry from sphere center
    public func findClosestPoint(s : inout BoundingSphere, i : inout Interaction,
                                 recordNormal : bool = false) -> bool
    {
        // apply inverse transform to sphere
        var sInv : BoundingSphere = transformSphere(tInv, s);

        // find closest point
        var didFindClosestPoint : bool = aggregate.findClosestPoint(sInv, i, recordNormal);

        // apply transform to sphere and interaction
        s.r2 = transformSphere(t, sInv).r2;
        if (didFindClosestPoint)
        {
            transformInteraction(t, tInv, s.c, true, i);
            return true;
        }

        return false;
    }

    // finds closest silhouette point on aggregate geometry from sphere center
    public func findClosestSilhouettePoint(s : inout BoundingSphere, flipNormalOrientation : bool,
                                           squaredMinRadius : float, precision : float,
                                           i : inout Interaction) -> bool
    {
        // apply inverse transform to sphere
        var sInv : BoundingSphere = transformSphere(tInv, s);
        var sMin : BoundingSphere = BoundingSphere(s.c, squaredMinRadius);
        var sMinInv : BoundingSphere = transformSphere(tInv, sMin);

        // find closest silhouette point
        var didFindClosestSilhouettePoint : bool = aggregate.findClosestSilhouettePoint(
            sInv, flipNormalOrientation, sMinInv.r2, precision, i);

        // apply transform to sphere and interaction
        s.r2 = transformSphere(t, sInv).r2;
        if (didFindClosestSilhouettePoint)
        {
            transformInteraction(t, tInv, s.c, true, i);
            return true;
        }

        return false;
    }
}
