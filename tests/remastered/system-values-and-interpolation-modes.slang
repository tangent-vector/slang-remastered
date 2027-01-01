//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry fragmentMain -stage fragment

// A parameter of an entry point names the system value that it holds with the attribute
// `[SystemValue(...)]`, and states how the rasterizer interpolates it with the attribute
// `[InterpolationMode(...)]`. The test checks the decorations that the attributes give
// the inputs and the output of a fragment entry point.
//
// This test is for the legacy front end, whose parser reads the form as a form of the
// legacy language.

// CHECK-DAG: OpDecorate %gl_FragCoord BuiltIn FragCoord
// CHECK-DAG: OpDecorate %{{.*}}noperspectiveValue NoPerspective
// CHECK-DAG: OpDecorate %{{.*}}nointerpolationValue Flat
// CHECK-DAG: OpDecorate %{{.*}}centroidValue Centroid
// CHECK-DAG: OpDecorate %{{.*}}sampleValue Sample
// CHECK-DAG: OpDecorate %{{.*}}color Location 0

[shader("fragment")]
entry_point fragmentMain(
    [SystemValue("Position")] position : float4,
    [InterpolationMode("noperspective")] noperspectiveValue : float2,
    [InterpolationMode("nointerpolation")] nointerpolationValue : int,
    [InterpolationMode("centroid")] centroidValue : float,
    [InterpolationMode("sample")] sampleValue : float,
    [SystemValue("Target", 0)] color : out float4)
{
    color = float4(
        position.x + noperspectiveValue.x,
        noperspectiveValue.y + float(nointerpolationValue),
        centroidValue,
        sampleValue);
}
