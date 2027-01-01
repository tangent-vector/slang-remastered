// An implementation containing an IValue* field (pointer to an interface).
// Dynamic dispatch on the outer interface unpacks the impl, which contains
// a pointer to another existential. Dereferencing that inner pointer and
// dispatching through it exercises nested existential access.
//
// This extends interface-ptr-in-impl.slang which only sets the IFoo* to
// nullptr without ever dereferencing it.
//
// The inner IValue* is obtained from a uniform buffer containing a serialized
// existential. Taking &local of an interface-typed variable is not supported.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IValue
{
    func get() -> int;
}

struct Literal : IValue
{
    var val : int;
    func get() -> int { return val; }
}

struct Doubled : IValue
{
    var val : int;
    func get() -> int { return val * 2; }
}

// Inner existential: Literal with val=20, tag=1.
// Literal::get returns 20.
//TEST_INPUT: set pInner = ubuffer(data=[0 0 1 0 20 0 0 0], stride=4);
//TEST_INPUT: type_conformance Literal:IValue = 1;
//TEST_INPUT: type_conformance Doubled:IValue = 2;
param pInner : IValue*;

interface IWrapper
{
    func evaluate() -> int;
}

struct IndirectWrapper : IWrapper
{
    var inner : IValue*;
    var bias : int;

    func evaluate() -> int
    {
        return inner->get() + bias;
    }
}

struct ConstWrapper : IWrapper
{
    var constant : int;

    func evaluate() -> int
    {
        return constant;
    }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // IndirectWrapper uses the uniform IValue* for its inner field.
    // Dispatches IWrapper -> unpacks IndirectWrapper -> dereferences inner
    // IValue* -> dispatches IValue -> Literal::get = 20, + bias 5 = 25
    var iw : IndirectWrapper;
    iw.inner = pInner;
    iw.bias = 5;
    var outer : IWrapper = iw;

    // CHECK: 25
    outputBuffer[0] = outer.evaluate();

    // Same IndirectWrapper with different bias.
    var iw2 : IndirectWrapper;
    iw2.inner = pInner;
    iw2.bias = -10;
    var outer2 : IWrapper = iw2;

    // 20 + (-10) = 10
    // CHECK: 10
    outputBuffer[1] = outer2.evaluate();

    // ConstWrapper for comparison -- no inner pointer.
    var cw : ConstWrapper;
    cw.constant = 77;
    var outer3 : IWrapper = cw;

    // CHECK: 77
    outputBuffer[2] = outer3.evaluate();
}
