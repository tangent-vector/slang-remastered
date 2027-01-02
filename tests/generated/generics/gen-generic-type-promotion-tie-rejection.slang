// THIS IS A GENERATED FILE. DO NOT EDIT!
// Instead, edit extras/test-generators/generate-generic-type-promotion-tests.py
// and regenerate by running:
//
//     python3 extras/test-generators/generate-generic-type-promotion-tests.py
//
// Equal-cost ties: generic parameter promotion inference.
// Tests 4 type pair combinations in both argument orders.
//
// Each pair's conversion costs tie in both directions and neither side is
// `bool` (which loses its ties by the compatibility rule), so neither type
// is better and inference fails instead of picking a side (issue #10164).
//TEST:SIMPLE(diag=CHECK,non-exhaustive):

func joinArgs<T>(a : T, b : T)
{
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    {
        var a : uint8_t = uint8_t(3);
        var b : intptr_t = intptr_t(7);
        joinArgs(a, b);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'uint8_t' and 'intptr_t'
*/
        joinArgs(b, a);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'intptr_t' and 'uint8_t'
*/
    }

    {
        var a : uint16_t = uint16_t(3);
        var b : intptr_t = intptr_t(7);
        joinArgs(a, b);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'uint16_t' and 'intptr_t'
*/
        joinArgs(b, a);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'intptr_t' and 'uint16_t'
*/
    }

    {
        var a : uint32_t = uint32_t(3u);
        var b : intptr_t = intptr_t(7);
        joinArgs(a, b);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'uint32_t' and 'intptr_t'
*/
        joinArgs(b, a);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'intptr_t' and 'uint32_t'
*/
    }

    {
        var a : int64_t = int64_t(3);
        var b : uintptr_t = uintptr_t(7);
        joinArgs(a, b);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'int64_t' and 'uintptr_t'
*/
        joinArgs(b, a);
/*CHECK: cannot deduce generic argument for 'T': conflicting requirements 'uintptr_t' and 'int64_t'
*/
    }
}
