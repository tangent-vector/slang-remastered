// uav-write.slang
//TEST:SIMPLE:

// Just confirming that code that writes to a UAV will type-check.

param gOutput : RWTexture2D<float4>;

func test(coord : uint2, value : float4) -> float4
{
    var value : float4 = value;
	// read
    value = value + gOutput[coord];

    // write
    gOutput[coord] = value;

    // read-modify-write
    gOutput[coord] += value;
	
	return value;
}