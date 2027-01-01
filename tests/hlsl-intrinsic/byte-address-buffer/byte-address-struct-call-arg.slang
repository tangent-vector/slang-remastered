// Check that a function called with a struct loaded from a byte-address buffer receives the
// loaded value, for a 144-byte struct without an array and for 20-byte structs that contain an
// array.
//
// Check that this holds whatever the form of the callee (a function, a generic function, a
// function with an interface-typed parameter, a `[noinline]` function, a method), wherever the
// array sits in the struct, for a read-only and for a writable buffer, when one call takes two
// loaded structs, when the argument is a field or an element of a field of the loaded struct,
// and when the loaded value is an array.
//
// Check that a struct loaded from a writable buffer keeps the value that the buffer held when
// the struct was loaded, when the buffer is written between the load and the call.
//
// Check that the shader compiles for SPIR-V, GLSL, Metal and WGSL.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type
//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry computeMain -stage compute

//TEST_INPUT:set pool = ubuffer(data=[1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32 33 34 35 36 37 38 39 40], stride=4)
param pool : ByteAddressBuffer;

//TEST_INPUT:set rwpool = ubuffer(data=[10 20 30 40 50], stride=4)
param rwpool : RWByteAddressBuffer;

//TEST_INPUT:set outb = out ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)
param outb : RWStructuredBuffer<uint>;

// The interface through which `useGeneric` and `useInterface` read a loaded struct.
interface ISum
{
    func sum() -> uint;
}

// 20 bytes, array after a scalar.
struct M : ISum
{
    var a : uint;
    var y : uint[4];
    func sum() -> uint { return a + y[3]; }
}

// 20 bytes, array before a scalar.
struct N
{
    var y : uint[4];
    var a : uint;
}

// 20 bytes, nested array.
struct Q
{
    var a : uint;
    var y : uint[2][2];
}

// 20 bytes, array between scalars.
struct R
{
    var a : uint;
    var y : uint[1];
    var b : uint; var c : uint; var d : uint;
}

// 144 bytes, no array.
struct B
{
    var v0 : uint4; var v1 : uint4; var v2 : uint4; var v3 : uint4; var v4 : uint4; var v5 : uint4; var v6 : uint4; var v7 : uint4; var v8 : uint4;
}

// The offset of `payload` depends on `T`.
struct Pair<T>
{
    var pad : T;
    var payload : M;
}

// A struct with an array of `M`, so that the argument of a call can be one element of a field.
struct Container
{
    var header : uint;
    var items : M[2];
}

// Each function combines the first and the last word of its arguments, so that a load at a wrong
// offset or of a wrong size changes its result.
func useFree(m : M) -> uint { return m.a + m.y[3]; }
func useGeneric<T : ISum>(v : T) -> uint { return v.sum(); }
func useInterface(v : ISum) -> uint { return v.sum(); }
[noinline] func useNoInline(m : M) -> uint { return m.a + m.y[3]; }
func useInterleaved(n : N) -> uint { return n.a * 10 + n.y[0]; }
func useNested(q : Q) -> uint { return q.a * 100 + q.y[1][1]; }
func useBetween(r : R) -> uint { return r.a * 1000 + r.y[0] * 100 + r.d; }
func useLarge(b : B) -> uint { return b.v0.x + b.v8.w; }
[noinline] func useTwo(first : M, second : M) -> uint { return first.a * 100 + second.y[3]; }
[noinline] func useArray(values : uint[5]) -> uint { return values[0] * 100 + values[4]; }

// SPIRV: OpEntryPoint GLCompute %computeMain
// GLSL: void main()
// METAL: void computeMain(
// WGSL: fn computeMain(
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    outb[0] = useFree(pool.Load<M>(0));
    outb[1] = useGeneric(pool.Load<M>(4));
    outb[2] = useInterface(pool.Load<M>(8));
    outb[3] = useNoInline(pool.Load<M>(12));
    outb[4] = useFree(rwpool.Load<M>(0));
    outb[5] = useInterleaved(pool.Load<N>(0));
    outb[6] = useNested(pool.Load<Q>(0));
    outb[7] = useBetween(pool.Load<R>(4));
    outb[8] = useLarge(pool.Load<B>(0));
    outb[9] = useLarge(pool.LoadAligned<B>(16, 16));

    // A method called on the loaded struct.
    outb[10] = pool.Load<M>(16).sum();

    // Two loaded structs in one call.
    outb[11] = useTwo(pool.Load<M>(id.x + 20), pool.Load<M>(id.x + 8));

    // The same field of two structs of different types, loaded at the same offset.
    outb[12] = useNoInline(pool.Load<Pair<uint>>(id.x + 4).payload);
    outb[13] = useNoInline(pool.Load<Pair<uint4>>(id.x + 4).payload);

    // An element of an array field of the loaded struct.
    outb[14] = useNoInline(pool.LoadAligned<Container>(id.x * 44 + 8, 4).items[id.x + 1]);

    // A loaded array.
    outb[15] = useArray(pool.Load<uint[5]>(id.x + 8));

    // A write to the buffer between the load and the call.
    var saved : M = rwpool.Load<M>(0);
    rwpool.Store<uint>(0, 1000);
    outb[16] = useNoInline(saved);
    outb[17] = rwpool.Load<uint>(0);

    // CHECK: 6
    // CHECK-NEXT: 8
    // CHECK-NEXT: 10
    // CHECK-NEXT: 12
    // CHECK-NEXT: 60
    // CHECK-NEXT: 51
    // CHECK-NEXT: 105
    // CHECK-NEXT: 2306
    // CHECK-NEXT: 37
    // CHECK-NEXT: 45
    // CHECK-NEXT: 14
    // CHECK-NEXT: 607
    // CHECK-NEXT: 10
    // CHECK-NEXT: 16
    // CHECK-NEXT: 22
    // CHECK-NEXT: 307
    // CHECK-NEXT: 60
    // CHECK-NEXT: 1000
}
