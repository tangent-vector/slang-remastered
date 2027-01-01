//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[Differentiable]
func _clamp(x : float, min : float, max : float) -> float
{
    return clamp(x, min, max);
}

[Differentiable]
func _clamp3(x : float3, min : float3, max : float3) -> float3
{
    return clamp(x, min, max);
}

[Differentiable]
func _clamp_equiv(x : float, _min : float, _max : float) -> float
{
    return max(_min, min(_max, x));
}

[Differentiable]
func _clamp_equiv(x : float3, _min : float3, _max : float3) -> float3
{
    return max(_min, min(_max, x));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // x in between max and min
    {
        var dpx : dpfloat = dpfloat(2.0, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp)(dpx, dpmin, dpmax);
        outputBuffer[0] = res.d; // Expected: 0.1
    }

    // x less than min
    {
        var dpx : dpfloat = dpfloat(0.5, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp)(dpx, dpmin, dpmax);
        outputBuffer[1] = res.d; // Expected: 0.3
    }

    // x greater than max
    {
        var dpx : dpfloat = dpfloat(4.0, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp)(dpx, dpmin, dpmax);
        outputBuffer[2] = res.d; // Expected: 0.2
    }

    // float3 version with one in between, one below min and one above max.
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 0.5, 4.0), float3(0.1, 0.1, 0.1));
        var dpmax : dpfloat3 = dpfloat3(float3(3.0, 3.0, 3.0), float3(0.2, 0.2, 0.2));
        var dpmin : dpfloat3 = dpfloat3(float3(1.0, 1.0, 1.0), float3(0.3, 0.3, 0.3));

        var res : dpfloat3 = fwd_diff(_clamp3)(dpx, dpmin, dpmax);
        outputBuffer[3] = res.d.x; // Expected: 0.1
        outputBuffer[4] = res.d.y; // Expected: 0.3
        outputBuffer[5] = res.d.z; // Expected: 0.2
    }

    // Equivalent to the first test, but with a different implementation of clamp
    {
        var dpx : dpfloat = dpfloat(2.0, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp_equiv)(dpx, dpmin, dpmax);
        outputBuffer[6] = res.d; // Expected: 0.1
    }

    // Equivalent to the second test, but with a different implementation of clamp
    {
        var dpx : dpfloat = dpfloat(0.5, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp_equiv)(dpx, dpmin, dpmax);
        outputBuffer[7] = res.d; // Expected: 0.3
    }

    // Equivalent to the third test, but with a different implementation of clamp
    {
        var dpx : dpfloat = dpfloat(4.0, 0.1);
        var dpmax : dpfloat = dpfloat(3.0, 0.2);
        var dpmin : dpfloat = dpfloat(1.0, 0.3);

        var res : dpfloat = fwd_diff(_clamp_equiv)(dpx, dpmin, dpmax);
        outputBuffer[8] = res.d; // Expected: 0.2
    }

    // Equivalent to the fourth test, but with a different implementation of clamp
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 0.5, 4.0), float3(0.1, 0.1, 0.1));
        var dpmax : dpfloat3 = dpfloat3(float3(3.0, 3.0, 3.0), float3(0.2, 0.2, 0.2));
        var dpmin : dpfloat3 = dpfloat3(float3(1.0, 1.0, 1.0), float3(0.3, 0.3, 0.3));

        var res : dpfloat3 = fwd_diff(_clamp_equiv)(dpx, dpmin, dpmax);
        outputBuffer[9] = res.d.x; // Expected: 0.1
        outputBuffer[10] = res.d.y; // Expected: 0.3
        outputBuffer[11] = res.d.z; // Expected: 0.2
    }

    // Reverse-mode tests.

    // x in between max and min
    {
        var dpx : dpfloat = dpfloat(2.0, 0.0);
        var dpmax : dpfloat = dpfloat(3.0, 0.0);
        var dpmin : dpfloat = dpfloat(1.0, 0.0);

        bwd_diff(_clamp)(dpx, dpmin, dpmax, 1.0);

        outputBuffer[12] = dpx.d; // Expected: 1.0
        outputBuffer[13] = dpmin.d; // Expected: 0.0
        outputBuffer[14] = dpmax.d; // Expected: 0.0
    }

    // x less than min
    {
        var dpx : dpfloat = dpfloat(0.5, 0.0);
        var dpmax : dpfloat = dpfloat(3.0, 0.0);
        var dpmin : dpfloat = dpfloat(1.0, 0.0);

        bwd_diff(_clamp)(dpx, dpmin, dpmax, 1.0);

        outputBuffer[15] = dpx.d; // Expected: 0.0
        outputBuffer[16] = dpmin.d; // Expected: 1.0
        outputBuffer[17] = dpmax.d; // Expected: 0.0
    }

    // x greater than max
    {
        var dpx : dpfloat = dpfloat(4.0, 0.0);
        var dpmax : dpfloat = dpfloat(3.0, 0.0);
        var dpmin : dpfloat = dpfloat(1.0, 0.0);

        bwd_diff(_clamp)(dpx, dpmin, dpmax, 1.0);

        outputBuffer[18] = dpx.d; // Expected: 0.0
        outputBuffer[19] = dpmin.d; // Expected: 0.0
        outputBuffer[20] = dpmax.d; // Expected: 1.0
    }

    // float3 version with one in between, one below min and one above max.
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 0.5, 4.0), float3(0.0, 0.0, 0.0));
        var dpmax : dpfloat3 = dpfloat3(float3(3.0, 3.0, 3.0), float3(0.0, 0.0, 0.0));
        var dpmin : dpfloat3 = dpfloat3(float3(1.0, 1.0, 1.0), float3(0.0, 0.0, 0.0));

        bwd_diff(_clamp3)(dpx, dpmin, dpmax, float3(0.1, 0.2, 0.3));

        outputBuffer[21] = dpx.d.x; // Expected: 0.1
        outputBuffer[22] = dpx.d.y; // Expected: 0.0
        outputBuffer[23] = dpx.d.z; // Expected: 0.0
        outputBuffer[24] = dpmin.d.x; // Expected: 0.0
        outputBuffer[25] = dpmin.d.y; // Expected: 0.2
        outputBuffer[26] = dpmin.d.z; // Expected: 0.0
        outputBuffer[27] = dpmax.d.x; // Expected: 0.0
        outputBuffer[28] = dpmax.d.y; // Expected: 0.0
        outputBuffer[29] = dpmax.d.z; // Expected: 0.3
    }

    // New tests: Forward-mode tests for derivative propagation at the edges with clamp(x, 0, 1)
    {
        // Lower edge: x exactly = 0
        var dpx : dpfloat = dpfloat(0.0, 0.4);
        var dpmin : dpfloat = dpfloat(0.0, 0.8);
        var dpmax : dpfloat = dpfloat(1.0, 0.5);
        var res : dpfloat = fwd_diff(_clamp)(dpx, dpmin, dpmax);
        outputBuffer[30] = res.d; // Expected: 0.4 (propagated from x)
    }

    {
        // Upper edge: x exactly = 1
        var dpx : dpfloat = dpfloat(1.0, 0.7);
        var dpmin : dpfloat = dpfloat(0.0, 0.8);
        var dpmax : dpfloat = dpfloat(1.0, 0.9);
        var res : dpfloat = fwd_diff(_clamp)(dpx, dpmin, dpmax);
        outputBuffer[31] = res.d; // Expected: 0.7 (propagated from x)
    }

    // Reverse-mode tests for derivative propagation at the edges with clamp(x, 0, 1)
    {
        // Lower edge: x exactly = 0
        var dpx : dpfloat = dpfloat(0.0, 0.0);
        var dpmin : dpfloat = dpfloat(0.0, 0.0);
        var dpmax : dpfloat = dpfloat(1.0, 0.0);
        bwd_diff(_clamp)(dpx, dpmin, dpmax, 1.0);
        outputBuffer[32] = dpx.d;   // Expected: 1.0 (propagated from x)
        outputBuffer[33] = dpmin.d; // Expected: 0.0
        outputBuffer[34] = dpmax.d; // Expected: 0.0
    }

    {
        // Upper edge: x exactly = 1
        var dpx : dpfloat = dpfloat(1.0, 0.0);
        var dpmin : dpfloat = dpfloat(0.0, 0.0);
        var dpmax : dpfloat = dpfloat(1.0, 0.0);
        bwd_diff(_clamp)(dpx, dpmin, dpmax, 1.0);
        outputBuffer[35] = dpx.d;   // Expected: 1.0 (propagated from x)
        outputBuffer[36] = dpmin.d; // Expected: 0.0
        outputBuffer[37] = dpmax.d; // Expected: 0.0
    }
}
