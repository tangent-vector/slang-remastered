// bit-cast-16-bit.slang

//TEST:COMPARE_COMPUTE(targets=vk):-render-feature int16,half

//TEST_INPUT:ubuffer(data=[0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16], stride=4):name inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

func readI(index : inout int) -> int16_t { return int16_t(inputBuffer[(index++) & 0xF]); }
func readU(index : inout int) -> uint16_t { return uint16_t(int16_t(inputBuffer[(index++) & 0xF])); }
func readF(index : inout int) -> float16_t { return float16_t(float(inputBuffer[(index++) & 0xF])); }

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func write(initial : int, index : inout int, value : uint)
{
    let tmp = index++;
    if((tmp & 3) == initial)
    {
        outputBuffer[tmp & 0xF] = int(value);
    }
}

func write(initial : int, index : inout int, value : uint16_t)
{
    write(initial, index, uint(value));
}

func write(initial : int, index : inout int, value : int16_t)
{
    write(initial, index, uint(int(value)));
}

func write(initial : int, index : inout int, value : float16_t)
{
    write(initial, index, asuint(float(value)));
}


func test(initial : int)
{
    var input : int = initial;
    var output : int = 0;

    // Scalar
    {
        let i = readI(input);
        let u = readU(input);
        let f = readF(input);

        // int->float
        let a = asfloat16(i);
        write(initial, output, a);

        // float->uint
        let b = asuint16(f);
        write(initial, output, b);

        // uint->int
        let c = asint16(u);
        write(initial, output, c);

        // float->float
        let d = asfloat16(f);
        write(initial, output, d);
    }

    // Vector
    {
        let i = int16_t2(readI(input), readI(input));
        let u = uint16_t2(readU(input), readU(input));
        let f = float16_t2(readF(input), readF(input));

        // uint->float
        let a = asfloat16(u);
        write(initial, output, a.x);
        write(initial, output, a.y);

        // float->int
        let b = asint16(f);
        write(initial, output, b.x);
        write(initial, output, b.y);

        // int->uint
        let c = asuint16(i);
        write(initial, output, c.x);
        write(initial, output, c.y);

        // int->int
        let d = asint16(i);
        write(initial, output, d.x);
        write(initial, output, d.y);
    }

}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    test(dispatchThreadID.x);
}
