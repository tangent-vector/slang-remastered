//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -g2

// Test for debug variable handling with generic parameters and structs containing resources
// This test ensures that structs containing StructuredBuffer fields don't get invalid DebugVar instructions

param gData : StructuredBuffer<uint4>;

interface IGeometryReader
{
    func read(attributeIndex : uint) -> float4;
}

struct PositionReader : IGeometryReader
{
    func read(vertexIndex : uint) -> float4
    {
        return m_geometryBuffer[vertexIndex];
    }

    init(geometryBuffer : StructuredBuffer<uint4>)
    {
        m_geometryBuffer = geometryBuffer;
    }

    var m_geometryBuffer : StructuredBuffer<uint4>;
}

func test<Reader: IGeometryReader>(reader : Reader) -> float4
{
    var pos : float4 = reader.read(0);
    return pos;
}

param result : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    let reader = PositionReader(gData);
    var pos : float4 = test(reader);
    
    result[0] = pos;
}

// Verify that debug info is generated but no invalid DebugVar for struct with StructuredBuffer
// CHECK: OpExtInst %void {{.*}} DebugExpression

// Ensure we have the expected legitimate debug variables
// CHECK: pos{{.*}}DebugLocalVariable{{.*}}
// CHECK: vertexIndex{{.*}}DebugLocalVariable{{.*}}

// After legitimate debug vars, ensure we don't create debug vars for non-debuggable types
// Specifically check that we don't create debug vars for variables containing StructuredBuffer:
// - No debug var for 'reader' (PositionReader struct instance)
// - No debug var for 'm_geometryBuffer' (StructuredBuffer field)
// The absence of these variables in the output proves the fix is working
// CHECK-NOT: reader{{.*}}DebugLocalVariable{{.*}}
// CHECK-NOT: m_geometryBuffer{{.*}}DebugLocalVariable{{.*}}
// CHECK-NOT: geometryBuffer{{.*}}DebugLocalVariable{{.*}}

// Verify the function ends properly
// CHECK: OpFunctionEnd