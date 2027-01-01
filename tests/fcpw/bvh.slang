implementing fcpw;
include aggregate;
include geometry;
include bvh_node;

public @Compile let FCPW_BVH_MAX_DEPTH : uint = 64;

public struct TraversalStack
{
    public var node : uint;      // node index
    public var distance : float; // minimum distance (parametric, squared, ...) to this node

    // constructor
    public init()
    {
        node = 0;
        distance = 0.0;
    }
}

public struct Bvh<N : IBvhNode, P : IPrimitive, S : ISilhouette> : IAggregate
{
    public var nodes : RWStructuredBuffer<N>;
    public var primitives : StructuredBuffer<P>;
    public var silhouettes : StructuredBuffer<S>;

    // updates the bounding volume of an aggregate leaf node
    [mutating]
    internal func refitLeafNode(nodeIndex : uint)
    {
        // update leaf node's bounding box
        var pMin : float3 = float3(FLT_MAX, FLT_MAX, FLT_MAX);
        var pMax : float3 = float3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        var node : N = nodes[nodeIndex];
        var nPrimitives : uint = node.getNumPrimitives();

        for (var p : uint = 0; p < nPrimitives; p++)
        {
            var primitiveIndex : uint = node.getPrimitiveOffset() + p;
            var primitiveBox : BoundingBox = primitives[primitiveIndex].getBoundingBox();
            pMin = min(pMin, primitiveBox.pMin);
            pMax = max(pMax, primitiveBox.pMax);
        }

        node.setBoundingBox(BoundingBox(pMin, pMax));

        if (node.hasBoundingCone())
        {
            // update leaf node's bounding cone
            var axis : float3 = float3(0.0, 0.0, 0.0);
            var centroid : float3 = 0.5 * (pMin + pMax);
            var halfAngle : float = 0.0;
            var radius : float = 0.0;
            var anySilhouettes : bool = false;
            var silhouettesHaveTwoAdjacentFaces : bool = true;
            var nSilhouettes : uint = node.getNumSilhouettes();

            for (var p : uint = 0; p < nSilhouettes; p++)
            {
                var silhouetteIndex : uint = node.getSilhouetteOffset() + p;
                var silhouette : S = silhouettes[silhouetteIndex];
                axis += silhouette.getNormal(0);
                axis += silhouette.getNormal(1);
                radius = max(radius, length(silhouette.getCentroid() - centroid));
                silhouettesHaveTwoAdjacentFaces = silhouettesHaveTwoAdjacentFaces &&
                                                  silhouette.hasTwoAdjacentFaces();
                anySilhouettes = true;
            }

            if (!anySilhouettes)
            {
                halfAngle = -M_PI;
            }
            else if (!silhouettesHaveTwoAdjacentFaces)
            {
                halfAngle = M_PI;
            }
            else
            {
                var axisNorm : float = length(axis);
                if (axisNorm > FLT_EPSILON)
                {
                    axis /= axisNorm;

                    for (var p : uint = 0; p < nSilhouettes; p++)
                    {
                        var silhouetteIndex : uint = node.getSilhouetteOffset() + p;
                        for (var k : uint = 0; k < 2; k++)
                        {
                            var n : float3 = silhouettes[silhouetteIndex].getNormal(k);
                            var angle : float = acos(max(-1.0, min(1.0, dot(axis, n))));
                            halfAngle = max(halfAngle, angle);
                        }
                    }
                }
            }

            node.setBoundingCone(BoundingCone(axis, halfAngle, radius));
        }
    }

    // updates the bounding volume of an aggregate internal node
    [mutating]
    internal func refitInternalNode(nodeIndex : uint)
    {
        // update internal node's bounding box
        var node : N = nodes[nodeIndex];
        var leftNodeIndex : uint = nodeIndex + 1;
        var rightNodeIndex : uint = nodeIndex + node.getRightChildOffset();
        var leftNode : N = nodes[leftNodeIndex];
        var rightNode : N = nodes[rightNodeIndex];

        var leftBox : BoundingBox = leftNode.getBoundingBox();
        var rightBox : BoundingBox = rightNode.getBoundingBox();
        var mergedBox : BoundingBox = mergeBoundingBoxes(leftBox, rightBox);
        node.setBoundingBox(mergedBox);

        if (node.hasBoundingCone())
        {
            // update internal node's bounding cone
            var leftCone : BoundingCone = leftNode.getBoundingCone();
            var rightCone : BoundingCone = rightNode.getBoundingCone();
            var mergedCone : BoundingCone = mergeBoundingCones(leftCone, rightCone,
                                                         leftBox.getCentroid(),
                                                         rightBox.getCentroid(),
                                                         mergedBox.getCentroid());
            node.setBoundingCone(mergedCone);
        }
    }

    // updates the bounding volume of an aggregate node
    // NOTE: assumes node indices are provided in bottom-up order
    [mutating]
    public func refit(nodeIndex : uint)
    {
        if (nodes[nodeIndex].isLeaf())
        {
            refitLeafNode(nodeIndex);
        }
        else
        {
            refitInternalNode(nodeIndex);
        }
    }

    // intersects aggregate geometry with ray
    public func intersect(r : inout Ray, checkForOcclusion : bool, i : inout Interaction) -> bool
    {
        var traversalStack : TraversalStack[FCPW_BVH_MAX_DEPTH];
        var distToChildNodes : float4 = float4(0.0, 0.0, 0.0, 0.0);
        var rootBox : BoundingBox = nodes[0].getBoundingBox();
        var didIntersect : bool = false;

        if (rootBox.intersect(r, distToChildNodes[0], distToChildNodes[1]))
        {
            traversalStack[0].node = 0;
            traversalStack[0].distance = distToChildNodes[0];
            var stackPtr : int = 0;

            while (stackPtr >= 0)
            {
                // pop off the next node to work on
                var currentNodeIndex : uint = traversalStack[stackPtr].node;
                var currentDist : float = traversalStack[stackPtr].distance;
                stackPtr--;

                // if this node is further than the closest found intersection, continue
                if (currentDist > r.tMax)
                {
                    continue;
                }

                var node : N = nodes[currentNodeIndex];
                if (node.isLeaf())
                {
                    // intersect primitives in leaf node
                    var nPrimitives : uint = node.getNumPrimitives();
                    for (var p : uint = 0; p < nPrimitives; p++)
                    {
                        var c : Interaction;
                        var primitiveIndex : uint = node.getPrimitiveOffset() + p;
                        var didIntersectPrimitive : bool = primitives[primitiveIndex].intersect(r, checkForOcclusion, c);

                        if (didIntersectPrimitive)
                        {
                            if (checkForOcclusion)
                            {
                                i.index = c.index;
                                return true;
                            }

                            didIntersect = true;
                            r.tMax = min(r.tMax, c.d);
                            i = c;
                        }
                    }
                }
                else
                {
                    // intersect child nodes
                    var leftNodeIndex : uint = currentNodeIndex + 1;
                    var leftBox : BoundingBox = nodes[leftNodeIndex].getBoundingBox();
                    var didIntersectLeft : bool = leftBox.intersect(r, distToChildNodes[0], distToChildNodes[1]);

                    var rightNodeIndex : uint = currentNodeIndex + node.getRightChildOffset();
                    var rightBox : BoundingBox = nodes[rightNodeIndex].getBoundingBox();
                    var didIntersectRight : bool = rightBox.intersect(r, distToChildNodes[2], distToChildNodes[3]);

                    // which nodes did we intersect?
                    if (didIntersectLeft && didIntersectRight)
                    {
                        // assume that the left child is closer
                        var closer : uint = leftNodeIndex;
                        var other : uint = rightNodeIndex;

                        // ... if the right child was actually closer, swap the relavent values
                        if (distToChildNodes[2] < distToChildNodes[0])
                        {
                            var tmpDist : float = distToChildNodes[0];
                            distToChildNodes[0] = distToChildNodes[2];
                            distToChildNodes[2] = tmpDist;

                            var tmpNodeIndex : uint = closer;
                            closer = other;
                            other = tmpNodeIndex;
                        }

                        // it's possible that the nearest primitive is still in the other node,
                        // but we'll check the farther-away node later.

                        // push the further node first, then the closer node
                        stackPtr++;
                        traversalStack[stackPtr].node = other;
                        traversalStack[stackPtr].distance = distToChildNodes[2];

                        stackPtr++;
                        traversalStack[stackPtr].node = closer;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (didIntersectLeft)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = leftNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (didIntersectRight)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = rightNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[2];
                    }
                }
            }
        }

        return didIntersect;
    }

    // intersects aggregate geometry with sphere
    public func intersect<T : IBranchTraversalWeight>(s : BoundingSphere, randNums : float3,
                                                      branchTraversalWeight : T,
                                                      i : inout Interaction) -> bool
    {
        var distToChildNodes : float4 = float4(0.0, 0.0, 0.0, 0.0);
        var rootBox : BoundingBox = nodes[0].getBoundingBox();
        var currentNodeIndex : uint = 0;
        var selectedPrimitiveIndex : uint = UINT_MAX;
        var didIntersect : bool = false;

        if (rootBox.overlap(s, distToChildNodes[0], distToChildNodes[1]))
        {
            var maxDistToChildNode : float = distToChildNodes[1];
            var traversalPdf : float = 1.0;
            var u : float = randNums[0];
            var stackPtr : int = 0;

            while (stackPtr >= 0)
            {
                // pop off the next node to work on
                stackPtr--;

                var node : N = nodes[currentNodeIndex];
                if (node.isLeaf())
                {
                    // probabilistically select a primitive
                    var totalPrimitiveWeight : float = 0.0;
                    var nPrimitives : uint = node.getNumPrimitives();
                    for (var p : uint = 0; p < nPrimitives; p++)
                    {
                        var c : Interaction;
                        var didIntersectPrimitive : bool = false;
                        var primitiveIndex : uint = node.getPrimitiveOffset() + p;
                        var primitive : P = primitives[primitiveIndex];

                        if (maxDistToChildNode <= s.r2)
                        {
                            didIntersectPrimitive = true;
                            c.d = primitive.getSurfaceArea();
                            c.index = primitive.getIndex();
                        }
                        else
                        {
                            didIntersectPrimitive = primitive.intersect(s, c);
                        }

                        if (didIntersectPrimitive)
                        {
                            didIntersect = true;
                            totalPrimitiveWeight += c.d;
                            var selectionProb : float = c.d / totalPrimitiveWeight;

                            if (u < selectionProb)
                            {
                                u = u / selectionProb; // rescale to [0,1)
                                i = c;
                                i.d *= traversalPdf;
                                selectedPrimitiveIndex = primitiveIndex;
                            }
                            else
                            {
                                u = (u - selectionProb) / (1.0 - selectionProb);
                            }
                        }
                    }

                    if (totalPrimitiveWeight > 0.0)
                    {
                        i.d /= totalPrimitiveWeight;
                    }
                }
                else
                {
                    // probabilistically select one child node to traverse
                    var leftNodeIndex : uint = currentNodeIndex + 1;
                    var leftBox : BoundingBox = nodes[leftNodeIndex].getBoundingBox();
                    var overlapsLeft : bool = leftBox.overlap(s, distToChildNodes[0], distToChildNodes[1]);
                    var weightLeft : float = overlapsLeft ? 1.0 : 0.0;
                    if (weightLeft > 0.0)
                    {
                        var u : float3 = s.c - leftBox.getCentroid();
                        weightLeft *= branchTraversalWeight.compute(dot(u, u));
                    }

                    var rightNodeIndex : uint = currentNodeIndex + node.getRightChildOffset();
                    var rightBox : BoundingBox = nodes[rightNodeIndex].getBoundingBox();
                    var overlapsRight : bool = rightBox.overlap(s, distToChildNodes[2], distToChildNodes[3]);
                    var weightRight : float = overlapsRight ? 1.0 : 0.0;
                    if (weightRight > 0.0)
                    {
                        var u : float3 = s.c - rightBox.getCentroid();
                        weightRight *= branchTraversalWeight.compute(dot(u, u));
                    }

                    var totalTraversalWeight : float = weightLeft + weightRight;
                    if (totalTraversalWeight > 0.0)
                    {
                        stackPtr++;
                        var traversalProbLeft : float = weightLeft / totalTraversalWeight;
                        var traversalProbRight : float = 1.0 - traversalProbLeft;

                        if (u < traversalProbLeft)
                        {
                            u = u / traversalProbLeft; // rescale to [0,1)
                            currentNodeIndex = leftNodeIndex;
                            traversalPdf *= traversalProbLeft;
                            maxDistToChildNode = distToChildNodes[1];
                        }
                        else
                        {
                            u = (u - traversalProbLeft) / traversalProbRight; // rescale to [0,1)
                            currentNodeIndex = rightNodeIndex;
                            traversalPdf *= traversalProbRight;
                            maxDistToChildNode = distToChildNodes[3];
                        }
                    }
                }
            }
        }

        if (didIntersect)
        {
            if (i.index == UINT_MAX || selectedPrimitiveIndex == UINT_MAX)
            {
                didIntersect = false;
            }
            else
            {
                // sample a point on the selected geometric primitive
                var samplingPdf : float = primitives[selectedPrimitiveIndex].samplePoint(randNums.yz, i.uv, i.p, i.n);
                i.d *= samplingPdf;
            }
        }

        return didIntersect;
    }

    // finds closest point on aggregate geometry from sphere center
    public func findClosestPoint(s : inout BoundingSphere, i : inout Interaction,
                                 recordNormal : bool = false) -> bool
    {
        var traversalStack : TraversalStack[FCPW_BVH_MAX_DEPTH];
        var distToChildNodes : float4 = float4(0.0, 0.0, 0.0, 0.0);
        var rootBox : BoundingBox = nodes[0].getBoundingBox();
        var notFound : bool = true;

        if (rootBox.overlap(s, distToChildNodes[0], distToChildNodes[1]))
        {
            s.r2 = min(s.r2, distToChildNodes[1]);
            traversalStack[0].node = 0;
            traversalStack[0].distance = distToChildNodes[0];
            var stackPtr : int = 0;

            while (stackPtr >= 0)
            {
                // pop off the next node to work on
                var currentNodeIndex : uint = traversalStack[stackPtr].node;
                var currentDist : float = traversalStack[stackPtr].distance;
                stackPtr--;

                // if this node is further than the closest found primitive, continue
                if (currentDist > s.r2)
                {
                    continue;
                }

                var node : N = nodes[currentNodeIndex];
                if (node.isLeaf())
                {
                    // compute distance to primitives in leaf node
                    var nPrimitives : uint = node.getNumPrimitives();
                    for (var p : uint = 0; p < nPrimitives; p++)
                    {
                        var c : Interaction;
                        var primitiveIndex : uint = node.getPrimitiveOffset() + p;
                        var found : bool = primitives[primitiveIndex].findClosestPoint(s, c);

                        // keep the closest point only
                        if (found)
                        {
                            notFound = false;
                            s.r2 = min(s.r2, c.d * c.d);
                            i = c;
                        }
                    }
                }
                else
                {
                    // find distance to child nodes
                    var leftNodeIndex : uint = currentNodeIndex + 1;
                    var leftBox : BoundingBox = nodes[leftNodeIndex].getBoundingBox();
                    var overlapsLeft : bool = leftBox.overlap(s, distToChildNodes[0], distToChildNodes[1]);
                    s.r2 = min(s.r2, distToChildNodes[1]);

                    var rightNodeIndex : uint = currentNodeIndex + node.getRightChildOffset();
                    var rightBox : BoundingBox = nodes[rightNodeIndex].getBoundingBox();
                    var overlapsRight : bool = rightBox.overlap(s, distToChildNodes[2], distToChildNodes[3]);
                    s.r2 = min(s.r2, distToChildNodes[3]);

                    // which nodes do we overlap?
                    if (overlapsLeft && overlapsRight)
                    {
                        // assume that the left child is closer
                        var closer : uint = leftNodeIndex;
                        var other : uint = rightNodeIndex;

                        // ... if the right child was actually closer, swap the relavent values
                        if (distToChildNodes[0] == 0.0 && distToChildNodes[2] == 0.0)
                        {
                            if (distToChildNodes[3] < distToChildNodes[1])
                            {
                                var tmpNodeIndex : uint = closer;
                                closer = other;
                                other = tmpNodeIndex;
                            }
                        }
                        else if (distToChildNodes[2] < distToChildNodes[0])
                        {
                            var tmpDist : float = distToChildNodes[0];
                            distToChildNodes[0] = distToChildNodes[2];
                            distToChildNodes[2] = tmpDist;

                            var tmpNodeIndex : uint = closer;
                            closer = other;
                            other = tmpNodeIndex;
                        }

                        // it's possible that the nearest primitive is still in the other node,
                        // but we'll check the farther-away node later.

                        // push the further node first, then the closer node
                        stackPtr++;
                        traversalStack[stackPtr].node = other;
                        traversalStack[stackPtr].distance = distToChildNodes[2];

                        stackPtr++;
                        traversalStack[stackPtr].node = closer;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (overlapsLeft)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = leftNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (overlapsRight)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = rightNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[2];
                    }
                }
            }
        }

        if (!notFound && recordNormal)
        {
            i.n = primitives[i.index].getNormal();
        }

        return !notFound;
    }

    // finds closest silhouette point on aggregate geometry from sphere center
    public func findClosestSilhouettePoint(s : inout BoundingSphere, flipNormalOrientation : bool,
                                           squaredMinRadius : float, precision : float,
                                           i : inout Interaction) -> bool
    {
        if (squaredMinRadius >= s.r2)
        {
            return false;
        }

        var traversalStack : TraversalStack[FCPW_BVH_MAX_DEPTH];
        var distToChildNodes : float2 = float2(0.0, 0.0);
        var rootBox : BoundingBox = nodes[0].getBoundingBox();
        var notFound : bool = true;

        if (rootBox.overlap(s, distToChildNodes[0]))
        {
            traversalStack[0].node = 0;
            traversalStack[0].distance = distToChildNodes[0];
            var stackPtr : int = 0;

            while (stackPtr >= 0)
            {
                // pop off the next node to work on
                var currentNodeIndex : uint = traversalStack[stackPtr].node;
                var currentDist : float = traversalStack[stackPtr].distance;
                stackPtr--;

                // if this node is further than the closest found primitive, continue
                if (currentDist > s.r2)
                {
                    continue;
                }

                var node : N = nodes[currentNodeIndex];
                if (node.isLeaf())
                {
                    // compute distance to silhouettes in leaf node
                    var nSilhouettes : uint = node.getNumSilhouettes();
                    for (var p : uint = 0; p < nSilhouettes; p++)
                    {
                        var silhouetteIndex : uint = node.getSilhouetteOffset() + p;
                        var silhouette : S = silhouettes[silhouetteIndex];
                        if (silhouette.getIndex() == i.index)
                        {
                            // silhouette has already been checked
                            continue;
                        }

                        var c : Interaction;
                        var found : bool = silhouette.findClosestSilhouettePoint(
                            s, flipNormalOrientation, squaredMinRadius, precision, c);

                        // keep the closest silhouette point
                        if (found)
                        {
                            notFound = false;
                            s.r2 = min(s.r2, c.d * c.d);
                            i = c;

                            if (squaredMinRadius >= s.r2)
                            {
                                break;
                            }
                        }
                    }
                }
                else
                {
                    // find distance to child nodes
                    // NOTE: Slang does not support short-circuiting with the && operator, hence the clunky code
                    var leftNodeIndex : uint = currentNodeIndex + 1;
                    var leftNode : N = nodes[leftNodeIndex];
                    var leftCone : BoundingCone = leftNode.getBoundingCone();
                    var overlapsLeft : bool = leftCone.isValid();
                    if (overlapsLeft)
                    {
                        var leftBox : BoundingBox = leftNode.getBoundingBox();
                        overlapsLeft = leftBox.overlap(s, distToChildNodes[0]);
                        if (overlapsLeft)
                        {
                            var minAngleRange : float; var maxAngleRange : float;
                            overlapsLeft = leftCone.overlap(s.c, leftBox, distToChildNodes[0],
                                                            minAngleRange, maxAngleRange);
                        }
                    }

                    var rightNodeIndex : uint = currentNodeIndex + node.getRightChildOffset();
                    var rightNode : N = nodes[rightNodeIndex];
                    var rightCone : BoundingCone = rightNode.getBoundingCone();
                    var overlapsRight : bool = rightCone.isValid();
                    if (overlapsRight)
                    {
                        var rightBox : BoundingBox = rightNode.getBoundingBox();
                        overlapsRight = rightBox.overlap(s, distToChildNodes[1]);
                        if (overlapsRight)
                        {
                            var minAngleRange : float; var maxAngleRange : float;
                            overlapsRight = rightCone.overlap(s.c, rightBox, distToChildNodes[1],
                                                              minAngleRange, maxAngleRange);
                        }
                    }

                    // which nodes do we overlap?
                    if (overlapsLeft && overlapsRight)
                    {
                        // assume that the left child is closer
                        var closer : uint = leftNodeIndex;
                        var other : uint = rightNodeIndex;

                        // ... if the right child was actually closer, swap the relavent values
                        if (distToChildNodes[1] < distToChildNodes[0])
                        {
                            var tmpDist : float = distToChildNodes[0];
                            distToChildNodes[0] = distToChildNodes[1];
                            distToChildNodes[1] = tmpDist;

                            var tmpNodeIndex : uint = closer;
                            closer = other;
                            other = tmpNodeIndex;
                        }

                        // it's possible that the nearest primitive is still in the other node,
                        // but we'll check the farther-away node later.

                        // push the further node first, then the closer node
                        stackPtr++;
                        traversalStack[stackPtr].node = other;
                        traversalStack[stackPtr].distance = distToChildNodes[1];

                        stackPtr++;
                        traversalStack[stackPtr].node = closer;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (overlapsLeft)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = leftNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[0];
                    }
                    else if (overlapsRight)
                    {
                        stackPtr++;
                        traversalStack[stackPtr].node = rightNodeIndex;
                        traversalStack[stackPtr].distance = distToChildNodes[1];
                    }
                }
            }
        }

        return !notFound;
    }
}
