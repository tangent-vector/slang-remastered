#language slang remastered

//TEST:SIMPLE(diag=CHECK):

//
// Checks that, in a source file that begins with the directive `#language slang remastered`,
// the legacy front end reports the error `E40025` for a function whose result type is not `void`
// when execution can reach the end of the function's body without returning a value.
//
// The legacy front end reports that error only under the rules of Slang 202c or later, so the
// test shows that it reads `remastered` as a name for Slang 202c and not for an earlier language
// version. `language-directive-for-in.slang` checks the same reading of `remastered` through
// another rule of Slang 202c. If a later change makes one of the two rules hold in every
// language version, the test that uses that rule no longer checks the reading, and the test
// that uses the other rule still does.
//

// `reciprocal` returns no value when `value` is zero. The legacy front end reports the error at
// the name of the function. The label of the primary span of the error differs from the message
// of the error, so `slang-test` counts that span as a diagnostic of its own, and the test has
// two annotations for `E40025`: one matches the error, and the other matches its primary span.
func reciprocal(value : float) -> float
/*CHECK:
     ^^^^^^^^^^ E40025
     ^^^^^^^^^^ E40025
*/
{
    if (value != 0.0)
    {
        return 1.0 / value;
    }
}
