// Test that zero values in [numthreads] produce errors.

//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain

[shader("compute")]
[numthreads(0, 1, 1)]
/*CHECK:
 ^^^^^^^^^^ invalid 'numthreads' value
 ^^^^^^^^^^ expected a positive integer in 'numthreads' attribute, got '0'
*/
entry_point computeMain()
{}
