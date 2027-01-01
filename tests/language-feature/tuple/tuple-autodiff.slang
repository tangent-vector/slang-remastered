
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// This is a test modified from autodiff/reverse-struct-multi-write.slang to test that
// tuple types can be autodiff'ed the same way as struct types.

//TEST_INPUT:ubuffer(data=[1 2], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias A = Tuple<float, Tuple<float, float>>;

[Differentiable]
func f(a : A) -> A
{
    // Read/writes to local struct variables won't be SSA'd out by default.
    // The backward diff preparation pass will kick in to create temp vars for them.
    var aout : A;
    aout._1._1 = 2 * a._1._0;
    aout._1._1 = aout._1._1 + 2 * a._1._0;
    aout._1._0 = aout._1._1 + 5 * a._1._0;

    // The result should be equivalent to:
    /*
    A aout;
    var tmp = 2 * a.x;
    tmp = tmp + 2 * a.x;
    aout.y = tmp;
    aout.x = tmp + 5 * a.x;
    */
    return aout;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A = makeTuple(1.0, makeTuple(1.0, 2.0));

    var dpa = diffPair(a);

    var dout : A.Differential = makeTuple(1.0, makeTuple(1.0, 1.0));

    bwd_diff(f)(dpa, dout);
    // CHECK: 13
    outputBuffer[0] = dpa.d._1._0; // Expect: 13
    // CHECK: 0
    outputBuffer[1] = dpa.d._1._1; // Expect: 0
}
