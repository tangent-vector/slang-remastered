// Test that negative values in [numthreads] produce errors.

//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain

[shader("compute")]
[numthreads(-1, 1, 1)]
/*CHECK:
 ^^^^^^^^^^ invalid 'numthreads' value
 ^^^^^^^^^^ expected a positive integer in 'numthreads' attribute, got '-1'
*/
entry_point computeMain()
{}
