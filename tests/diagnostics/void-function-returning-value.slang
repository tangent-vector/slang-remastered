// void-function-returning-value.slang

// Confirm that we diagnose a `void` function that returns a value.

//TEST:SIMPLE(diag=CHK):-stage compute -entry main -target spirv

func good()
{
	// Explicit cast to `void` is okay.
	return void(1);
}

func bad()
{
	// Implicit cast to `void` is not allowed.
	return 1;
//CHK:  ^ type mismatch in expression
//CHK:  ^ expected an expression of type 'void', got 'int'
//CHK:  ^ explicit conversion from 'int' to 'void' is possible
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main(
    [SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    good();
    bad();
}
