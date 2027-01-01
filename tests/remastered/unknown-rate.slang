//TEST:SIMPLE(diag=CHECK):

// The name after `@` must be the name of a rate. The annotation below has two lines,
// because the test runner counts the label of the primary span of an error as a diagnostic
// of its own when the label differs from the message of the error.

@Bogus var counter : int = 0;
/*CHECK:
^ E31410
^ E31410
*/

func read() -> int
{
    return counter;
}
