implementing fcpw;
include math_constants;

public struct Interaction
{
    public var p : float3;   // interaction point associated with query
    public var n : float3;   // normal at interaction point
    public var uv : float2;  // uv coordinates of interaction point
    public var d : float;    // distance to interaction point
    public var index : uint; // index of primitive/silhouette associated with interaction point

    // constructor
    public init()
    {
        p = float3(0.0, 0.0, 0.0);
        n = float3(0.0, 0.0, 0.0);
        uv = float2(0.0, 0.0);
        d = FLT_MAX;
        index = UINT_MAX;
    }
}
