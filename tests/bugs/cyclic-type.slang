//TEST:SIMPLE(diag=CHECK):-target spirv

struct TA
{
    var tb : TB;
}

struct TB
/*CHECK:
       ^^ type contains cyclic reference
       ^^ type 'array<TA,2>' contains cyclic reference to itself.
*/
{
    var ta : TA[2];
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point main()
{
    var ta : TA;
    ta.tb.ta[0] = ta;
}