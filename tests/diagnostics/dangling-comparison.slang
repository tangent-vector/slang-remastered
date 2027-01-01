//TEST:SIMPLE(diag=diag,exit-code=0):

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(
    [SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : int = 1;
    a == 2; // warn
/*diag:
      ^^ result of '==' not used
      ^^ result of '==' not used, did you intend '='?
*/
    (a == 2); // ok.
}
