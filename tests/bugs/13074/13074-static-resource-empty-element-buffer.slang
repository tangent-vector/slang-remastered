// CPU-style targets run empty-type legalization without running resource-type legalization. This
// buffer's element type changes during that step, but the selected global remains one value for
// resource-global replacement.
//
//TEST:SIMPLE: -target spirv -entry testMain -stage compute -validate-ir -o 13074-static-resource-empty-element-buffer.cpp

struct Empty
{}

param inputBuffer : StructuredBuffer<Empty>;
param output : RWStructuredBuffer<uint>;
@Strand var cachedBuffer : StructuredBuffer<Empty> = inputBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point testMain()
{
    var elementCount : uint;
    var elementStride : uint;
    cachedBuffer.GetDimensions(elementCount, elementStride);
    output[0] = elementCount + elementStride;
}
