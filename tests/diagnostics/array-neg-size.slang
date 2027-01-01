// array-zero-size.slang

// Test that array size cannot be zero

//TEST:SIMPLE(diag=CHECK):

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    bar();
}
func bar() -> int[-1];
//CHECK:           ^ error E30025
//CHECK:           ^ array size must be non-negative.
