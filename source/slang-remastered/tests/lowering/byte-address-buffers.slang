// byte-address-buffers.slang

//
// A byte address buffer is a buffer of bytes, in which a program reads a value of a
// type that it chooses at a location, and writes one there when the buffer is an
// `RWByteAddressBuffer`. The core module declares two structs for byte address buffers,
// `ByteAddressBuffer` and `RWByteAddressBuffer`, and the IR has a type of its own for
// each. A call of a function of the two structs lowers to an instruction of the IR, and
// this test lowers a call of each name and number of arguments.
//

struct Sample
{
    var weight : Float;
    var index : Int;
}

param input : ByteAddressBuffer;
param output : RWByteAddressBuffer;

//
// A call of a function that loads lowers to a `byteAddressBufferLoad` of the buffer, of
// the location as a `UInt`, and of an alignment. The alignment zero promises nothing
// about the location beyond the multiple of 4 that every call promises. A location that
// is an integer literal stays an integer literal of the IR.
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
// `Load2`, `Load3` and `Load4` load a vector of `UInt`, and a call of one states the
// alignment zero, as a call of `Load` does.
//

func loadWords(location: UInt) -> UInt
{
    let two = input.Load2(location);
    let three = input.Load3(location);
    let four = input.Load4(location);
    return two.x + three.y + four.w;
}

//
// A call of `LoadAligned` states the natural alignment of the type of its value, which
// the IR computes with `getNaturalAlignment`, or the alignment that its second argument
// gives. An `RWByteAddressBuffer` declares the functions that load as well.
//

func loadAligned(location: UInt) -> Float
{
    let first = input.LoadAligned<Float>(location);
    let second = input.LoadAligned<Float>(location, 4);
    return first + second + output.Load<Float>(location);
}

//
// A call of a function that stores lowers to a `byteAddressBufferStore` of the buffer,
// of the location, of an alignment and of the value, and it takes the type of the value
// from its argument when the call states no generic argument.
//

func storeSample(location: UInt, sample: Sample)
{
    output.Store(location, sample);
    output.Store<Float>(location, sample.weight, 4);
    output.StoreAligned(0, sample.index);
}
