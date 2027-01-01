struct GeometryOutput
{
    [SystemValue("Position")] var position : float4;
    [vk.location(0)] var color : float4;
}


[shader("geometry")]
[maxvertexcount(3)]
entry_point main(
    outputStream : inout PointStream<GeometryOutput>
    )
{
}
