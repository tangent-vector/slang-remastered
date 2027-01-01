// A module-scope `static const` whose initializer calls a helper is also evaluated per thread
// when it is read by the initializer of a `static` global variable. Global value legalization
// copies the constant into that initializer, which `moveGlobalVarInitializationToEntryPoints`
// later moves into the entry point, so no call is left in a global initializer, which CUDA, C++
// and GLSL reject.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

[ForceInline]
func ceilDivNotReadNone(a : int, b : int) -> int
{
    return (a + b - 1) / b;
}

struct S
{
    var a : int; var b : int;
    init(x : int, y : int)
    {
        a = x;
        b = y;
    }
}

struct Holder
{
    static @Compile let arr : int[2] = int[2](ceilDivNotReadNone(10, 4), ceilDivNotReadNone(7, 2));
    static @Compile let structs : S[2] = S[2](S(5, 6), S(7, 8));
}

@Strand var fromArray : int = Holder.arr[1];
@Strand var fromStructs : S = Holder.structs[1];

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// No global constant is initialized by a call.
// CUDA-NOT: static const {{.*}} = {{[A-Za-z0-9_]+}}_0(
// CUDA: void computeMain(
// CPP-NOT: static const {{.*}} = {{[A-Za-z0-9_]+}}_0(
// CPP: void _computeMain(
// GLSL-NOT: const {{.*}} = {{[A-Za-z0-9_]+}}_0(
// GLSL: void main(

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = fromArray;
    outputBuffer[1] = Holder.arr[tid.x];
    outputBuffer[2] = fromStructs.a;
    outputBuffer[3] = Holder.structs[tid.x].b;
    // BUF: type: int32_t
    // BUF-NEXT: 4
    // BUF-NEXT: 3
    // BUF-NEXT: 7
    // BUF-NEXT: 6
}
