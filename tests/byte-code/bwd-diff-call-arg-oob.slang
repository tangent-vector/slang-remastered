// Reverse-mode `square`, `twice` and the two-input `mulAdd` must each return the correct gradient.

//TEST:INTERPRET(filecheck=CHECK):

[Differentiable]
float square(float x)
{
    return x * x;
}

[Differentiable]
float twice(float x)
{
    return x + x;
}

[Differentiable]
float mulAdd(float x, float y)
{
    return x * y + x;
}

int main()
{
    var dp = diffPair(3.0, 0.0);
    bwd_diff(square)(dp, 1.0f);
    // CHECK: dsquare: 6.000000
    printf("dsquare: %f\n", dp.d);

    var dp2 = diffPair(3.0, 0.0);
    bwd_diff(twice)(dp2, 1.0f);
    // CHECK: dtwice: 2.000000
    printf("dtwice: %f\n", dp2.d);

    var dx = diffPair(3.0, 0.0);
    var dy = diffPair(4.0, 0.0);
    bwd_diff(mulAdd)(dx, dy, 1.0f);
    // CHECK: dmulAdd: 5.000000 3.000000
    printf("dmulAdd: %f %f\n", dx.d, dy.d);

    return 0;
}
