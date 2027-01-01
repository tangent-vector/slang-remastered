//TEST:SIMPLE(diag=CHECK,non-exhaustive):

// An ordinary generic value parameter `N` that is not mentioned in any value
// parameter cannot be inferred from the call arguments, so the call should
// report which parameter could not be inferred.

func h<let N : int>(x : int) {}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    h(3);
/*CHECK:
     ^ generic parameter could not be inferred
     ^ could not infer generic argument for parameter 'N'
*/
}
