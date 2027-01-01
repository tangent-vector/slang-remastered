//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK):-output-using-type -xslang -matrix-layout-column-major
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK):-output-using-type -xslang -matrix-layout-row-major

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func selectDims<let N : int, let M : int>(cond : bool) -> int
{
    return select(
        matrix<bool, N, M>(cond),
        matrix<int, N, M>(1),
        matrix<int, N, M>(0)
    )[0][0];
}

func selectDimsDigit<let N : int, let M : int, let D : int>(x : int) -> int
{
    return selectDims<N, M>(((x >> D) & 0b1) == 0b1) << D;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x : int = 324;

    var s : int = 0;
    s += selectDimsDigit<2, 2, 0>(x);
    s += selectDimsDigit<2, 3, 1>(x);
    s += selectDimsDigit<2, 4, 2>(x);
    s += selectDimsDigit<3, 2, 3>(x);
    s += selectDimsDigit<3, 3, 4>(x);
    s += selectDimsDigit<3, 4, 5>(x);
    s += selectDimsDigit<4, 2, 6>(x);
    s += selectDimsDigit<4, 3, 7>(x);
    s += selectDimsDigit<4, 4, 8>(x);

    // CHK: 324
    outputBuffer[0] = s;
}
