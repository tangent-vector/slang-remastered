param outputBuffer : RWStructuredBuffer<float>;

func helper(value : float) -> float
{
	{
		return value;
	}
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
	outputBuffer[0] = helper(1.0);
}
