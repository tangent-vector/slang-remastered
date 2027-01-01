//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -xslang -force-glsl-scalar-layout

// AnyValue payloads must be packed at the *natural* layout offsets of the
// packed type: host code, `reinterpret`, and `getAnyValueSize` all assume
// them.
//
// This shape used to break that: the packing walk did not align struct
// starts, so `Profile` was packed at byte 12 instead of its natural
// offset 16 (8-aligned for `handle`), shifting every `Profile` field and
// reading back garbage. (Declaring `profile` before `color` made the
// layouts coincide and hid the bug.)
//
// The `reinterpret` block fails if any field is packed off its natural
// offset; the exact-fit `anyValueSize(40)` fails if the size side
// disagrees with the packing walk.

[anyValueSize(40)]
interface IInterface
{
    func Compute(which : int) -> uint;
}

struct Profile
{
    var factor : float;    // natural offset 16 inside Impl
    var handle : uint64_t; // natural offset 24 (8-byte aligned)
    var value : uint;      // natural offset 32
}

struct Impl : IInterface
{
    var color : float3;    // natural offset 0
    var profile : Profile; // natural offset 16: aligned to 8 for `handle`
    var extra : uint;      // natural offset 36

    func Compute(which : int) -> uint
    {
        switch (which)
        {
        case 0: return uint(color.x);
        case 1: return uint(profile.factor);
        case 2: return uint(profile.handle);
        case 3: return uint(profile.handle >> 32);
        case 4: return profile.value;
        default: return extra;
        }
    }
}

func GenericCompute<T : IInterface>(obj : T, which : int) -> uint
{
    return obj.Compute(which);
}

// One uint per 4 bytes of `Impl`'s natural layout.
struct Words
{
    var w : uint[10];
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var obj : Impl;
    obj.color = float3(10.0, 20.0, 30.0);
    obj.profile.factor = 4.0;
    obj.profile.handle = 0x1111111122222222ULL;
    obj.profile.value = 7777;
    obj.extra = 8888;

    // Dynamic dispatch must round-trip every field through the exact-fit
    // AnyValue payload.
    for (var i : int = 0; i < 6; i++)
        outputBuffer[i] = GenericCompute<Impl>(obj, i);
    // CHECK: 10
    // CHECK: 4
    // CHECK: 572662306
    // CHECK: 286331153
    // CHECK: 7777
    // CHECK: 8888

    // `reinterpret` packs into an AnyValue and unpacks the raw words, so it
    // observes the packed byte offsets directly: each field must sit at its
    // natural-layout offset.
    var words : Words = reinterpret<Words>(obj);
    outputBuffer[6] = words.w[4];  // factor at byte 16
    outputBuffer[7] = words.w[6];  // handle low word at byte 24
    outputBuffer[8] = words.w[7];  // handle high word at byte 28
    outputBuffer[9] = words.w[8];  // value at byte 32
    outputBuffer[10] = words.w[9]; // extra at byte 36
    // CHECK: 1082130432
    // CHECK: 572662306
    // CHECK: 286331153
    // CHECK: 7777
    // CHECK: 8888
}
