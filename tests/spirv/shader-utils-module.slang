// Module containing utility functions for debug tests
module shader_utils_module;

// Helper function to calculate distance from center
public func calculateDistanceFromCenterModule(uv : float2) -> float
{
    var center : float2 = float2(0.5, 0.5);
    return length(uv - center);
}

// Additional utility function - simple smoothstep fade
public func createRadialFadeModule(uv : float2, radius : float) -> float
{
    var dist : float = calculateDistanceFromCenterModule(uv);
    return smoothstep(radius, 0.0, dist);
}
