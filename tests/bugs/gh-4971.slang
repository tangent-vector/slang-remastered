//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct Test {
    var val : RWStructuredBuffer<int>;
    subscript(x : int, y : int)->int
    {
        get { return val[x * 3 + y]; }
        [nonmutating] set { val[x * 3 + y] = newValue; }
    }
}
param test : Test;

//TEST_INPUT: set test = {out ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4)};

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // test[0,0] should be a valid l-value here because although `test` is
    // a read-only parameter, the `set` accessor is marked as `nonmutating`,
    // which means that it can be called even when `test` is not mutable.

    // CHECK: 1
    test[0,0] = 1;
}