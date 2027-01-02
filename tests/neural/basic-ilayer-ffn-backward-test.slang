// Unit test for ILayer with multi-layer FFN (backward pass via autodiff).
// Exercises getOffset inside the differentiable function so the custom
// derivative of getOffset is used to propagate DifferentialPtrPair.
//
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUFFER):-xslang -experimental-feature -output-using-type

import slang.neural;

// Same 2-layer FFN as the forward test:
//   Layer1 (2->2): W1 = [[2,-1],[0.5,3]], b1 = [1,-2]  (6 params at offset 0)
//   Layer2 (2->1): W2 = [[-2,4]],          b2 = [0.5]   (3 params at offset 6)
// Total: 9 parameters

//TEST_INPUT: set parametersFloat = ubuffer(data=[2.0 -1.0 0.5 3.0  1.0 -2.0  -2.0 4.0  0.5], stride=4)
param parametersFloat : RWStructuredBuffer<float>;

//TEST_INPUT: set params = ubuffer(data=[0.0 0.0 0.0 0.0 0.0 0.0 0.0 0.0 0.0], stride=4)
param params : RWStructuredBuffer<float>.Handle;

//TEST_INPUT: set gradParams = ubuffer(data=[0.0 0.0 0.0 0.0 0.0 0.0 0.0 0.0 0.0], stride=4)
param gradParams : RWStructuredBuffer<float>.Handle;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=resultBuffer
param resultBuffer : RWStructuredBuffer<uint>;

typealias Address = BindlessAddress<float>;
typealias V2 = InlineVector<float, 2>;
typealias V1 = InlineVector<float, 1>;
typealias Act = IdentityActivation<float>;
typealias Layer1 = FFLayer<float, V2, V2, LinearLayout, Act, true>;
typealias Layer2 = FFLayer<float, V2, V1, LinearLayout, Act, true>;

func approxEqual(a : float, b : float, eps : float = 0.001) -> bool
{
    return abs(a - b) < eps;
}

// All address arithmetic happens inside the differentiable function,
// so getOffset's custom derivative propagates the DifferentialPtrPair.
[Differentiable]
func computeFFN(baseAddr : Address, input : V2, layer1 : Layer1, layer2 : Layer2) -> V1
{
    let layer1Addr = baseAddr.getOffset(0);
    let layer2Addr = baseAddr.getOffset(6);

    let h = layer1.eval<Address>(input, layer1Addr);
    return layer2.eval<Address>(h, layer2Addr);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    for (var i : int = 0; i < 9; i++)
    {
        params[i] = parametersFloat[i];
        gradParams[i] = 0.0;
    }

    let baseAddr = Address(params);
    let gradBaseAddr = Address(gradParams);

    var xArr : float[2] = float[2](1.5, -2.0);
    let x = V2(xArr);
    let layer1 = Layer1();
    let layer2 = Layer2();

    var baseAddrPair = DifferentialPtrPair<Address>(baseAddr, gradBaseAddr);
    var inputPair = diffPair(x);
    let dOutput = V1(1.0);

    bwd_diff(computeFFN)(baseAddrPair, inputPair, layer1, layer2, dOutput);

    // Expected gradients (dL/dy = [1]):
    //   Forward: h = W1*x + b1 = [6, -7.25], y = W2*h + b2 = -40.5
    //
    //   dL/dW1 = outer(W2^T * dL/dy, x) = outer([-2, 4], [1.5, -2])
    //     = [-3, 4, 6, -8]
    //   dL/db1 = W2^T * dL/dy = [-2, 4]
    //   dL/dW2 = outer(dL/dy, h) = [6, -7.25]
    //   dL/db2 = dL/dy = [1]
    var idx : uint = 0;
    resultBuffer[idx++] = uint(approxEqual(gradParams[0], -3.0));    // dW1[0,0]
    resultBuffer[idx++] = uint(approxEqual(gradParams[1],  4.0));    // dW1[0,1]
    resultBuffer[idx++] = uint(approxEqual(gradParams[2],  6.0));    // dW1[1,0]
    resultBuffer[idx++] = uint(approxEqual(gradParams[3], -8.0));    // dW1[1,1]
    resultBuffer[idx++] = uint(approxEqual(gradParams[4], -2.0));    // db1[0]
    resultBuffer[idx++] = uint(approxEqual(gradParams[5],  4.0));    // db1[1]
    resultBuffer[idx++] = uint(approxEqual(gradParams[6],  6.0));    // dW2[0,0]
    resultBuffer[idx++] = uint(approxEqual(gradParams[7], -7.25));   // dW2[0,1]
    resultBuffer[idx++] = uint(approxEqual(gradParams[8],  1.0));    // db2

    // BUFFER: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
}
