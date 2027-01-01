//TEST:SIMPLE(diag=CHECK):

// A rate is an `@` and the name of the rate, and an attribute has a name. The test checks
// that the parser reports a token that is not an identifier where such a name belongs,
// and reports nothing else about the rate or the attribute.
//
// Each annotation below has two lines, because the test runner counts the label of the
// primary span of an error as a diagnostic of its own when the label differs from the
// message of the error.
//
// This test is for the legacy front end, whose parser reads a rate as modifiers of the
// legacy language.

@3 var counter : int = 0;
/*CHECK:
 ^ E20001
 ^ E20001
*/

[] func getCounter() -> int
/*CHECK:
 ^ E20001
 ^ E20001
*/
{
    return counter;
}
