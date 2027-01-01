//TEST:SIMPLE(diag=CHECK): -target spirv

struct Test {
    var val : RWStructuredBuffer<int>;
    subscript(x : int, y : int)->int
    {
        get { return val[x * 3 + y]; }
        set { val[x * 3 + y] = newValue; }
    }
}
param test : Test;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // test[0,0] is not an l-value because `test` is a read-only parameter,
    // and the `set` accessor is by-default `mutating`, which means that it is
    // only callable when `test` itself is l-value.

    test[0,0] = 1;
//CHECK:      ^ left of '=' is not an l-value
//CHECK:      ^ left of '=' is not an l-value.

}