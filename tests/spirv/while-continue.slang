//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry main

// Test that we can transform a continue in a while loop to valid spirv.

param loopCount : int;

// CHECK: OpEntryPoint

func condition1() -> bool
{
    AllMemoryBarrier();
    return output[2] < 1;
}
func condition2() -> bool
{
    AllMemoryBarrier();
    return output[3] < 1;
}

param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var weight : float = 0.0;
    do 
    {
        if (condition2()) 
        { 
            continue;
        }
        AllMemoryBarrier();
    } while (condition1());

    while(condition1())
    {
        if (condition2())
        {
            continue;
        }
        AllMemoryBarrier();
    }

    output[0] = weight;
}
