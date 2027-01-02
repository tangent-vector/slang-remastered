// Comprehensive test for all activation functions in the neural module.
// This test uses InlineVector. For CooperativeMatrix accelerated WaveTangledVector tests,
// see activation-coopmat-vector-test.slang.
//
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUFFER):-xslang -experimental-feature -output-using-type

import slang.neural;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=testResult
param testResult : RWStructuredBuffer<uint>;

typealias Vec3 = InlineVector<float, 3>;

// Helper: check if two floats are approximately equal
func approxEqual(a : float, b : float, eps : float = 0.0001) -> bool
{
    return abs(a - b) < eps;
}

func approxEqualVec3(a : Vec3, b : Vec3, eps : float = 0.0001) -> bool
{
    return approxEqual(a[0], b[0], eps) &&
           approxEqual(a[1], b[1], eps) &&
           approxEqual(a[2], b[2], eps);
}

// Test 1: IdentityActivation - returns input unchanged
func testIdentity() -> bool
{
    var arr : float[3] = float[3](-1.0, 0.0, 2.5);
    let input = Vec3(arr);

    let output = IdentityActivation<float>().eval<Vec3>(input);

    // Expected: same as input
    return approxEqualVec3(output, input);
}

// Test 2: ReLU - max(x, 0)
func testReLU() -> bool
{
    var arr : float[3] = float[3](-2.0, 0.0, 3.0);
    let input = Vec3(arr);

    let output = ReLU<float>().eval<Vec3>(input);

    // Expected: [0, 0, 3]
    var expectedArr : float[3] = float[3](0.0, 0.0, 3.0);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected);
}

// Test 3: LeakyReLU - x < 0 ? alpha*x : x
func testLeakyReLU() -> bool
{
    var arr : float[3] = float[3](-2.0, 0.0, 3.0);
    let input = Vec3(arr);
    var alpha : float = 0.1;

    let output = LeakyReLU<float>(alpha).eval<Vec3>(input);

    // Expected: [-0.2, 0, 3]
    var expectedArr : float[3] = float[3](-0.2, 0.0, 3.0);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected);
}

// Test 4: Sigmoid - 1 / (1 + exp(-x))
func testSigmoid() -> bool
{
    var arr : float[3] = float[3](0.0, 1.0, -1.0);
    let input = Vec3(arr);

    let output = Sigmoid<float>().eval<Vec3>(input);

    // Expected: sigmoid(0)=0.5, sigmoid(1)≈0.7311, sigmoid(-1)≈0.2689
    var expectedArr : float[3] = float[3](0.5, 0.7310586, 0.2689414);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

// Test 5: TanhActivation - tanh(x)
func testTanh() -> bool
{
    var arr : float[3] = float[3](0.0, 1.0, -1.0);
    let input = Vec3(arr);

    let output = TanhActivation<float>().eval<Vec3>(input);

    // Expected: tanh(0)=0, tanh(1)≈0.7616, tanh(-1)≈-0.7616
    var expectedArr : float[3] = float[3](0.0, 0.7615942, -0.7615942);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

// Test 6: ExpActivation - exp(x)
func testExp() -> bool
{
    var arr : float[3] = float[3](0.0, 1.0, -1.0);
    let input = Vec3(arr);

    let output = ExpActivation<float>().eval<Vec3>(input);

    // Expected: exp(0)=1, exp(1)≈2.7183, exp(-1)≈0.3679
    var expectedArr : float[3] = float[3](1.0, 2.7182818, 0.3678794);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

// Test 7: SineActivation - sin(x)
func testSine() -> bool
{
    var pi : float = 3.14159265;
    var arr : float[3] = float[3](0.0, pi / 2.0, pi);
    let input = Vec3(arr);

    let output = SineActivation<float>().eval<Vec3>(input);

    // Expected: sin(0)=0, sin(pi/2)=1, sin(pi)≈0
    var expectedArr : float[3] = float[3](0.0, 1.0, 0.0);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

// Test 8: SiLU (Swish) - x * sigmoid(x)
func testSiLU() -> bool
{
    var arr : float[3] = float[3](0.0, 1.0, -1.0);
    let input = Vec3(arr);

    let output = SiLU<float>().eval<Vec3>(input);

    // Expected: SiLU(0)=0, SiLU(1)=1*sigmoid(1)≈0.7311, SiLU(-1)=-1*sigmoid(-1)≈-0.2689
    var expectedArr : float[3] = float[3](0.0, 0.7310586, -0.2689414);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

// Test 9: QuickGELU - x * sigmoid(1.702 * x)
func testQuickGELU() -> bool
{
    var arr : float[3] = float[3](0.0, 1.0, -1.0);
    let input = Vec3(arr);

    let output = QuickGELU<float>().eval<Vec3>(input);

    // Expected: QuickGELU(0)=0, QuickGELU(1)=1*sigmoid(1.702)≈0.8458, QuickGELU(-1)=-1*sigmoid(-1.702)≈-0.1542
    var expectedArr : float[3] = float[3](0.0, 0.8458, -0.1542);
    let expected = Vec3(expectedArr);
    return approxEqualVec3(output, expected, 0.001);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    testResult[0] = uint(testIdentity());
    testResult[1] = uint(testReLU());
    testResult[2] = uint(testLeakyReLU());
    testResult[3] = uint(testSigmoid());
    testResult[4] = uint(testTanh());
    testResult[5] = uint(testExp());
    testResult[6] = uint(testSine());
    testResult[7] = uint(testSiLU());
    testResult[8] = uint(testQuickGELU());

    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
    // BUFFER: 1
}
