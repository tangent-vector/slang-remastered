// byte-address-buffers.slang

//
// A byte address buffer is a buffer of bytes, in which a program reads and writes a
// value of a type that it chooses at a location. The core module declares two structs
// for byte address buffers, `ByteAddressBuffer` and `RWByteAddressBuffer`, and the IR
// has a type of its own for each. Each function of the two structs stands for an
// instruction of the IR, which this test lowers.
//

struct Sample
{
    var weight : Float;
    var index : Int;
}

param input : ByteAddressBuffer;
param output : RWByteAddressBuffer;

//
// A function that loads is a `byteAddressBufferLoad` of the buffer, of the location as
// a `UInt`, and of an alignment. The alignment zero promises nothing about the
// location. A location that is a constant stays a constant of the IR.
//

func loadWord(location: Int) -> UInt
{
    return input.Load(location) + input.Load(8);
}

func loadSample(location: UInt64) -> Sample
{
    return input.Load<Sample>(location);
}

//
// `LoadAligned` states the natural alignment of the type of its value, which the IR
// computes with `getNaturalAlignment`, or the alignment that its second argument
// states. `Load2`, `Load3` and `Load4` state the natural alignment of their vector.
//

func loadAligned(location: UInt) -> Float
{
    let first = input.LoadAligned<Float>(location);
    let second = input.LoadAligned<Float>(location, 4);
    return first + second;
}

func loadWords(location: UInt) -> Vector<UInt, 2>
{
    return input.Load2(location);
}

//
// A function that stores is a `byteAddressBufferStore` of the buffer, of the location,
// of an alignment and of the value, and it takes the type of the value from its
// argument when the call states none.
//

func storeSample(location: UInt, sample: Sample)
{
    output.Store(location, sample);
    output.Store<Float>(location, sample.weight, 4);
    output.StoreAligned(0, sample.index);
}
