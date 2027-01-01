//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

// Test for requirment/implementation conformance given mismatch

public interface IAtomicAddable_Error1
{
    [require(sm_5_0, glsl)]
    [require(sm_5_0, hlsl)]
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int64_t);
//CHECK:        ^^^^^^^^^ see declaration of 'atomicAdd'
}
public struct AtomicAddable_Error1 : IAtomicAddable_Error1
{
    [require(sm_5_0, glsl)]
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int64_t) { }
//CHECK:        ^^^^^^^^^ requirement missing target/stage support
//CHECK:        ^^^^^^^^^ requirement 'atomicAdd' must have the same target/stage support as the implementation; 'atomicAdd' is missing 'hlsl'
}

public interface IAtomicAddable_Error2
{
    [require(sm_5_0, glsl)]
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int64_t);
//CHECK:        ^^^^^^^^^ see declaration of 'atomicAdd'
}
public struct AtomicAddable_Error2 : IAtomicAddable_Error2
{
    [require(sm_5_0, glsl)]
    [require(sm_5_0, hlsl)]
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int64_t) { }
//CHECK:        ^^^^^^^^^ dependencies not compatible on target
//CHECK:        ^^^^^^^^^ 'atomicAdd' has dependencies that are not compatible on the required compilation target 'hlsl'.
}

// Test that we do not error (should be implicitly inferring capabilities)
// CHECK-NOT: error

public interface IAtomicAddable3
{
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int);
}

public struct AtomicAddable_Error4 : IAtomicAddable3
{
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int) { buf.InterlockedAdd(addr, value); }
}

public struct AtomicAddable_Error5 : IAtomicAddable3
{
    public func atomicAdd(buf : RWByteAddressBuffer, addr : uint, value : int) { buf.InterlockedAddI64(addr, value); }
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
}
