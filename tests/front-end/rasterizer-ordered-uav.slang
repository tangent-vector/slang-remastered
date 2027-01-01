// rasterizer-ordered-uav.slang
//TEST:SIMPLE:

// Confirm that the `RasterizerOrdered*` types are supported

struct S { var a : float4; }

param b0 : RasterizerOrderedBuffer<float4>;
param b1 : RasterizerOrderedByteAddressBuffer;
param b2 : RasterizerOrderedStructuredBuffer<S>;
param b3 : RasterizerOrderedTexture1D<float4>;
param b4 : RasterizerOrderedTexture1DArray;
param b5 : RasterizerOrderedTexture2D;
param b6 : RasterizerOrderedTexture2DArray<float4>;
param b7 : RasterizerOrderedTexture3D<int>;


func test(coord : uint4, value : float4) -> float4
{
	var value : float4 = value;
	value += b0[coord.x];

	// TODO: use the rest of the `b*`

	return value;
}
