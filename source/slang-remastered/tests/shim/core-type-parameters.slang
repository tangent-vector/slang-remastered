// The shim describes a program parameter of a parameter group type or of a byte address
// buffer type to the rest of the compiler, and the back end generates code for what
// lowering emits for such a parameter and for a variable with a storage rate. The
// CTest test `slangc-remastered-compiles-core-type-parameters`, which
// `source/slang-remastered/CMakeLists.txt` registers, compiles this file with every
// warning as an error, and expects the entry point in the SPIR-V that results.

struct Settings
{
    var scale : Int;
    var offsets : Int[4];
}

param settings : ConstantBuffer<Settings>;
param limits : ParameterBlock<Settings>;
param input : ByteAddressBuffer;
param output : RWByteAddressBuffer;

@Strand var count : Int = 2;
@Group var total : Int;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : Vector<UInt, 3>)
{
    let location = threadID.x * 4u;
    let loaded = input.Load<Int>(location);
    count += settings.scale + limits.offsets[1];
    total = count;
    output.Store(location, loaded * count + total);
}
