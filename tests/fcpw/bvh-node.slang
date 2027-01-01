implementing fcpw;
include bounding_volumes;

public interface IBvhNode
{
    // returns the bounding box of the node
    func getBoundingBox() -> BoundingBox;

    // sets the bounding box of the node
    [mutating]
    func setBoundingBox(box_ : BoundingBox);

    // checks if the node has a bounding cone
    func hasBoundingCone() -> bool;

    // returns the bounding cone of the node
    func getBoundingCone() -> BoundingCone;

    // sets the bounding cone of the node
    [mutating]
    func setBoundingCone(cone_ : BoundingCone);

    // checks if the node is a leaf node
    func isLeaf() -> bool;

    // returns the offset to the right child of the interior node
    func getRightChildOffset() -> uint;

    // returns the number of primitives in the node
    func getNumPrimitives() -> uint;

    // returns the offset to the first primitive of the leaf node
    func getPrimitiveOffset() -> uint;

    // returns the number of silhouettes in the node
    func getNumSilhouettes() -> uint;

    // returns the offset to the first silhouette of the leaf node
    func getSilhouetteOffset() -> uint;
}

public struct BvhNode : IBvhNode
{
    public var box : BoundingBox;
    public var nPrimitives : uint;
    public var offset : uint;

    // returns the bounding box of the node
    public func getBoundingBox() -> BoundingBox
    {
        return box;
    }

    // sets the bounding box of the node
    [mutating]
    public func setBoundingBox(box_ : BoundingBox)
    {
        box = box_;
    }

    // checks if the node has a bounding cone
    public func hasBoundingCone() -> bool
    {
        return false;
    }

    // returns the bounding cone of the node
    public func getBoundingCone() -> BoundingCone
    {
        return BoundingCone();
    }

    // sets the bounding cone of the node
    [mutating]
    public func setBoundingCone(cone_ : BoundingCone)
    {
        // do nothing
    }

    // checks if the node is a leaf node
    public func isLeaf() -> bool
    {
        return nPrimitives > 0;
    }

    // returns the offset to the right child of the interior node
    public func getRightChildOffset() -> uint
    {
        return offset;
    }

    // returns the number of primitives in the node
    public func getNumPrimitives() -> uint
    {
        return nPrimitives;
    }

    // returns the offset to the first primitive of the leaf node
    public func getPrimitiveOffset() -> uint
    {
        return offset;
    }

    // returns the number of silhouettes in the node
    public func getNumSilhouettes() -> uint
    {
        return 0;
    }

    // returns the offset to the first silhouette of the leaf node
    public func getSilhouetteOffset() -> uint
    {
        return 0;
    }
}

public struct SnchNode : IBvhNode
{
    public var box : BoundingBox;
    public var cone : BoundingCone;
    public var nPrimitives : uint;
    public var offset : uint;
    public var nSilhouettes : uint;
    public var silhouetteOffset : uint;

    // returns the bounding box of the node
    public func getBoundingBox() -> BoundingBox
    {
        return box;
    }

    // sets the bounding box of the node
    [mutating]
    public func setBoundingBox(box_ : BoundingBox)
    {
        box = box_;
    }

    // checks if the node has a bounding cone
    public func hasBoundingCone() -> bool
    {
        return true;
    }

    // returns the bounding cone of the node
    public func getBoundingCone() -> BoundingCone
    {
        return cone;
    }

    // sets the bounding cone of the node
    [mutating]
    public func setBoundingCone(cone_ : BoundingCone)
    {
        cone = cone_;
    }

    // checks if the node is a leaf node
    public func isLeaf() -> bool
    {
        return nPrimitives > 0;
    }

    // returns the offset to the right child of the interior node
    public func getRightChildOffset() -> uint
    {
        return offset;
    }

    // returns the number of primitives in the node
    public func getNumPrimitives() -> uint
    {
        return nPrimitives;
    }

    // returns the offset to the first primitive of the leaf node
    public func getPrimitiveOffset() -> uint
    {
        return offset;
    }

    // returns the number of silhouettes in the node
    public func getNumSilhouettes() -> uint
    {
        return nSilhouettes;
    }

    // returns the offset to the first silhouette of the leaf node
    public func getSilhouetteOffset() -> uint
    {
        return silhouetteOffset;
    }
}
