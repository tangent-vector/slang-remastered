//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -xslang -g0

struct Coord
{
    var coords : uint[8];
    subscript(index : int) -> uint
    {
        get { return coords[index]; }
        set { coords[index] = newValue; }
    }

    init(c0 : int, c1 : int)
    {
        coords[0] = uint(c0);
        coords[1] = uint(c1);
    }
}

struct BufferSink
{
    var data : int*;
    var rank : int;
    var strides : int[8];

    func store(coord : Coord, value : int)
    {
        var offset : uint = 0;
        [ForceUnroll]
        for (var i : int = 0; i < 3; i++)
        {
            if (i >= rank)
                break;
            offset += coord[i] * strides[i];
        }
        data[offset] = value;
    }
}

//TEST_INPUT: set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : int*;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var sink : BufferSink;
    sink.data = output;
    sink.rank= 2;
    sink.strides[0] = 2;
    sink.strides[1] = 1;
    sink.store(Coord(0, 0), 1);
    sink.store(Coord(0, 1), 2);
    sink.store(Coord(1, 0), 3);
    sink.store(Coord(1, 1), 4);
}
// CHECK: 1
// CHECK: 2
// CHECK: 3
// CHECK: 4