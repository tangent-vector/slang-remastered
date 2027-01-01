//TEST:SIMPLE(diag=CHECK,exit-code=0):

// "Obviously" unreachable code.

func foo() -> int
{
	return 1;

	// The following statements can never be reached.
	var x : int = 0;
/*CHECK:
 ^^^ unreachable code detected
*/
	return x;
}
