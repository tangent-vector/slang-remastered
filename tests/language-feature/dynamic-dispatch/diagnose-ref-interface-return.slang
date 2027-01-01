// Tests that ref accessors returning interface types are rejected (#10244).
//TEST:SIMPLE(diag=CHECK): -target spirv

// Returning a reference to an interface-typed value is incompatible
// with dynamic dispatch. Interface values are stored as existential
// tuples (RTTI + WitnessTableID + AnyValue), and a reference into
// that storage bypasses the pack/unpack mechanism needed for AnyValue
// marshalling. Read-only access may appear to work, but mutation
// through such a reference corrupts the AnyValue buffer and crashes
// at runtime (segfault observed on CPU target).
//
// This test verifies that the compiler rejects ref accessors when
// the value type is or contains a dynamic-dispatch interface.

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
    [mutating] func setValue(v : float);
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v; }
    [mutating] func setValue(nv : float) { v = nv; }
}

struct ImplB : IFoo
{
    var v : float;
    func getValue() -> float { return v * 2; }
    [mutating] func setValue(nv : float) { v = nv; }
}

// Scenario 1: Property ref accessor with direct interface type.
struct ContainerPropRef
{
    var stored : IFoo;
    property val : IFoo
    {
        get { return stored; }
        ref { return stored; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'IFoo' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 2: Subscript ref accessor with direct interface type.
struct CollectionSubRef
{
    var items : IFoo[2];
    subscript(i : int) -> IFoo
    {
        get { return items[i]; }
        ref { return items[i]; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'IFoo' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 3: Property ref accessor with struct containing interface.
struct Wrapper
{
    var item : IFoo;
}

struct ContainerStructRef
{
    var w : Wrapper;
    property val : Wrapper
    {
        get { return w; }
        ref { return w; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'Wrapper' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 4: Property ref accessor with Tuple containing interface.
typealias TupleWithInterface = Tuple<IFoo, float>;

struct ContainerTupleRef
{
    var t : TupleWithInterface;
    property val : TupleWithInterface
    {
        get { return t; }
        ref { return t; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'Tuple<IFoo, float>' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 5: Property ref accessor with Optional containing interface.
struct ContainerOptionalRef
{
    var opt : Optional<IFoo>;
    property val : Optional<IFoo>
    {
        get { return opt; }
        ref { return opt; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'Optional<IFoo>' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 6: Generic struct with interface type parameter.
// The check must apply generic substitutions to see through Box<IFoo>.
struct Box<T>
{
    var item : T;
}

struct ContainerGenericRef
{
    var b : Box<IFoo>;
    property val : Box<IFoo>
    {
        get { return b; }
        ref { return b; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'Box<IFoo>' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 7: Array of interface type.
struct ContainerArrayRef
{
    var arr : IFoo[4];
    property val : IFoo[4]
    {
        get { return arr; }
        ref { return arr; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'IFoo[4]' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// Scenario 8: Nested depth > 1 (struct containing struct containing interface).
struct Inner
{
    var item : IFoo;
}

struct Outer
{
    var inner : Inner;
}

struct ContainerNestedRef
{
    var o : Outer;
    property val : Outer
    {
        get { return o; }
        ref { return o; }
//CHECK:^^^ ref accessor incompatible with dynamic dispatch
//CHECK:^^^ 'ref' accessor returning type 'Outer' is incompatible with dynamic dispatch because interface types require AnyValue marshalling.
    }
}

// --- Positive tests: these should NOT produce error 52012 ---

// Positive 1: ref accessor on a concrete (non-interface) type is fine.
struct ContainerConcreteRef
{
    var stored : float;
    property val : float
    {
        get { return stored; }
        ref { return stored; }
    }
}

// Positive 2: get-only accessor on interface type is fine (no ref).
struct ContainerGetOnly
{
    var stored : IFoo;
    property val : IFoo
    {
        get { return stored; }
    }
}

// Positive 3: get/set accessor on interface type is fine (no ref).
struct ContainerSetOnly
{
    var stored : IFoo;
    property val : IFoo
    {
        get { return stored; }
        set { stored = newValue; }
    }
}

// Positive 4: COM interface with ref accessor is fine (COM uses vtable, not AnyValue).
[COM("BE18F5D2-4522-4AB0-A6EE-1D157FA2B084")]
interface ICom
{
    func getValue() -> float;
}

struct ContainerComRef
{
    var stored : ICom;
    property val : ICom
    {
        get { return stored; }
        ref { return stored; }
    }
}

// CHECK-NOT: E52012

func factory(id : uint) -> IFoo
{
    if (id == 0) return ImplA(1.0);
    return ImplB(2.0);
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var c1 : ContainerPropRef;
    c1.stored = factory(dispatchThreadID.x);
    outputBuffer[0] = c1.val.getValue();

    var c2 : CollectionSubRef;
    c2.items[0] = factory(0);
    c2.items[1] = factory(1);
    outputBuffer[1] = c2[0].getValue();

    var c3 : ContainerStructRef;
    c3.w.item = factory(dispatchThreadID.x);
    outputBuffer[2] = c3.val.item.getValue();
}
