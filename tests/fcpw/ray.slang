implementing fcpw;

public struct Ray
{
    public var o : float3;    // ray origin
    public var d : float3;    // ray direction
    public var dInv : float3; // 1 over ray direction (coordinate-wise)
    public var tMax : float;  // max ray distance

    // constructor
    public init(o_ : float3, d_ : float3, tMax_ : float)
    {
        o = o_;
        d = d_;
        dInv = float3(1.0, 1.0, 1.0) / d_;
        tMax = tMax_;
    }
}
