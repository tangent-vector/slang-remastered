//TEST:SIMPLE(diag=CHK,exit-code=0): -target spirv -entry computeMain

// Both out and inout parameters
// should have this treated as writes
func out_test(tmp : int, x : out int)
{
    x = tmp;
}

// Permuting arguments to ensure that
// the correct argument is checked
func inout_test(x : inout int, tmp : int)
{
    x = tmp;
}

// __ref parameters should also be fine
func ref_test(x : ref int, tmp : int)
{
    x = tmp;
}

func undefined_function_use()
{
    var x : int;
    var tmp : int = 1;

    out_test(x, tmp);
//CHK:      ^ use of uninitialized variable
//CHK:      ^ use of uninitialized variable 'x'

    inout_test(tmp, x);
//CHK:        ^ use of uninitialized variable
//CHK:        ^ use of uninitialized variable 'x'
}

func out_function_use()
{
    var x : int;
    var tmp : int = 1;

    // Acts as a write
    out_test(tmp, x);

    // Rest are fine now
    out_test(x, tmp);
    inout_test(tmp, x);
}

func inout_function_use()
{
    var x : int;
    var tmp : int = 1;

    // Acts as a write
    inout_test(x, tmp);

    // Rest are fine now
    out_test(x, tmp);
    inout_test(tmp, x);
}

func ref_function_use()
{
    var x : int;
    var tmp : int = 1;

    // Acts as a write
    ref_test(x, tmp);

    // Rest are fine now
    out_test(x, tmp);
    inout_test(tmp, x);
}

// Likewise for generic functions
@Strand var ord_gen_result : int;

func ordinary_generic<T>(x : T)
{
    ord_gen_result = __slang_noop_cast<int, T>(x);
}

func unordinary_generic<T>(x : out T)
{
    x = __slang_noop_cast<T, int>(1);
}

func undefined_generic_use()
{
    var x : int;

    ordinary_generic(x);
//CHK:              ^ use of uninitialized variable
//CHK:              ^ use of uninitialized variable 'x'
}

func ok_generic_use()
{
    var x : int;
    unordinary_generic(x);
    ordinary_generic(x);
}

// A generic interface method lowers through an unresolved witness-method specialization while this
// diagnostic pass runs. Its call-site type still records each parameter direction. We use that
// signature to classify the first argument as a possible write and the second argument as a read,
// without requiring a concrete method body.
interface IGenericWriter
{
    func writeOut<T>(value : out int, tag : T);

    func writeInOut<T>(value : inout int, tag : T);

    func writeRef<T>(value : ref int, tag : T);
}

// Exercise by-value reads and writable-argument warning suppression on generic interface calls.
//
// The first case diagnoses the uninitialized tag. The remaining cases exercise the heuristic's
// possible-write classification without claiming that it proves definite initialization.
func useGenericInterfaceWriter<TWriter : IGenericWriter>(writer : TWriter) -> int
{
    var initializedInput : float = 0.0;

    // A by-value tag is read even when the other argument is an output destination.
    var uninitializedInput : float;
    var valueFromUninitializedInput : int;
    writer.writeOut(valueFromUninitializedInput, uninitializedInput);
//CHK:             ^ use of uninitialized variable
//CHK:             ^ use of uninitialized variable 'uninitializedInput'

    // The single-category heuristic treats each writable first argument as a possible write,
    // including `inout` and `__ref`; it does not separately record their incoming reads.
    var outValue : int;
    writer.writeOut(outValue, initializedInput);

    var inOutValue : int;
    writer.writeInOut(inOutValue, initializedInput);

    var refValue : int;
    writer.writeRef(refValue, initializedInput);

    // Later reads do not produce warnings after these possible writes. This checks suppression,
    // not a proof that the unresolved methods definitely initialize their arguments.
    return outValue + inOutValue + refValue;
}

// Check proper handling of aliases passed
func f()
{
    var dim : int3;

    // Should have no warnings
    out_test(1, dim.x);
}

[Shader("compute")]
[NumThreads(4, 1, 1)]
func computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
}
