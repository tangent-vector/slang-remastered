// A module-scope `static const` whose initializer calls a helper with an effect, here an atomic
// add, is evaluated in the function that uses it. Global value legalization copies the initializer
// there and removes the original at module scope. CUDA, C++, GLSL, Metal and WGSL cannot initialize
// a global with a call, and HLSL would run the effect again when it initializes the global.
//
// `Holder.kPair` is a struct built by one call. `Holder.arr` is an array whose elements are calls,
// so each element call is an operand of the array. Both are read once, so each call runs once.
// `Unused.kUnused` is never read, so its call never runs.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT: set counters = out ubuffer(data=[5 10], stride=4)
param counters : RWStructuredBuffer<Atomic<int>>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

struct Pair
{
    var a : int;
    var b : int;
}

[ForceInline]
func snapshot() -> Pair
{
    var p : Pair = Pair(counters[0].add(1), 2);
    return p;
}

[ForceInline]
func bump() -> int
{
    return counters[1].add(1);
}

struct Holder
{
    static @Compile let kPair : Pair = snapshot();
    static @Compile let arr : int[2] = int[2](bump(), bump());
}

struct Unused
{
    static @Compile let kUnused : int = bump();
}

// GLSL-NOT: atomicAdd
// GLSL: void main(
// GLSL: atomicAdd
// CUDA-NOT: atomicAdd
// CUDA: void computeMain(
// CUDA: atomicAdd
// HLSL-NOT: InterlockedAdd
// HLSL: void computeMain(
// HLSL: InterlockedAdd
// METAL-NOT: atomic_fetch_add
// METAL: void computeMain(
// METAL: atomic_fetch_add
// WGSL-NOT: atomicAdd
// WGSL: fn computeMain(
// WGSL: atomicAdd

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = Holder.kPair.a;
    outputBuffer[tid.x + 1] = Holder.arr[tid.x];
    // The first counter goes from 5 to 6 and the second from 10 to 12; the results are the old
    // values of the first atomic add of each.
    // BUF: type: int32_t
    // BUF-NEXT: 6
    // BUF-NEXT: 12
    // BUF: type: int32_t
    // BUF-NEXT: 5
    // BUF-NEXT: 10
}
