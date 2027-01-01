//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

@Compile let X_SIZE : uint = 32;

func y<let x : int>(y : int) -> uint{return 0;}

func test(x : uint) -> uint
{
    var y : uint = 0;
    // With two stage parsing, we should be able to disambiguate this
    // from a generic function call.
    var surround_mask : uint = x +
        y<3?1:x>(X_SIZE) // generic call or comparison?
        ? 5 : 0;
    return surround_mask;
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 1
    outputBuffer[0] = test(1);
    // CHECK: 5
    outputBuffer[1] = test(33);
}