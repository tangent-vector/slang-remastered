//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

// A variety of tests to check for loop exit value inference.
// For all of these loops, we expect our inference pass to be able to
// infer the loop exit value correctly.
//
// Further, if the optimization pass runs successfully, then there should
// be absolutely no context stored for any of these tests.
//

// CHK_REPORT: note: no checkpoint contexts to report

[Differentiable]
func test_simple(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 3; i++)
    {
        t = t * float((i + 1));
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_strided'{{$}}
[Differentiable]
func test_strided(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 5; i+=2)
    {
        t = t * float((i + 1));
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_offset'{{$}}
[Differentiable]
func test_offset(y : float) -> float
{
    var t : float = y;

    for (var i : int = 2; i < 5; i+=2)
    {
        t = t * float((i + 1));
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_negative_stride'{{$}}
[Differentiable]
func test_negative_stride(y : float) -> float
{
    var t : float = y;

    for (var i : int = 7; i >= 1; i-=2)
    {
        t = t * float((i + 1));
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_nested'{{$}}
[Differentiable]
func test_nested(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 3; i++)
    {
        for (var j : int = 0; j < 3; j++)
        {
            t = t * float((i + 4 * j + 1));
        }
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_nested_with_offset'{{$}}
[Differentiable]
func test_nested_with_offset(y : float) -> float
{
    var t : float = y;

    for (var i : int = -3; i < 3; i++)
    {
        for (var j : int = -3; j < 3; j++)
        {
            t = t * ((abs(i) % 2) + (abs(j) % 2) + 1);
        }
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_nested_with_conditions'{{$}}
[Differentiable]
func test_nested_with_conditions(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 3; i++)
    {
        if (i % 2 == 0)
        {
            for (var j : int = 0; j < 3; j++)
            {
                if (j % 2 == 0)
                {
                    t = t * float((i + 4 * j + 1));
                }
            }
        }
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_with_continue'{{$}}
[Differentiable]
func test_with_continue(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 5; i++)
    {
        if (i % 2 == 0)
        {
            continue;
        }

        t = t * float((i + 1));
    }

    return t;
}

// CHK_REPORT-NOT: {{.*}}: 'test_nested_with_continue'{{$}}
[Differentiable]
func test_nested_with_continue(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 3; i++)
    {
        if (i % 2 == 0)
            continue;

        for (var j : int = 0; j < 3; j++)
        {
            if (j % 2 == 0)
                continue;

            if (j == 0)
                continue;

            t = t * float((i + 4 * j + 1));
        }
    }

    return t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = 0.0f; // CHECK: 0.000000

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // CHECK-NEXT: 6.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_strided)(dpa, 1.0f);
        outputBuffer[2] = dpa.d; // CHECK-NEXT: 15.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_offset)(dpa, 1.0f);
        outputBuffer[3] = dpa.d; // CHECK-NEXT: 15.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_negative_stride)(dpa, 1.0f);
        outputBuffer[4] = dpa.d; // CHECK-NEXT: 384.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested)(dpa, 1.0f);
        outputBuffer[5] = dpa.d;  // CHECK-NEXT: 1247400.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested_with_offset)(dpa, 1.0f);
        outputBuffer[6] = dpa.d; // CHECK-NEXT: 5159780352.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested_with_conditions)(dpa, 1.0f);
        outputBuffer[7] = dpa.d; // CHECK-NEXT: 297.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_with_continue)(dpa, 1.0f);
        outputBuffer[8] = dpa.d; // CHECK-NEXT: 8.000000
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested_with_continue)(dpa, 1.0f);
        outputBuffer[9] = dpa.d; // CHECK-NEXT: 6.000000
    }
}

//CHK-NOT: note