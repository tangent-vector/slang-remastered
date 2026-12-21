#language slang remastered

//TEST:SIMPLE(diag=CHECK,exit-code=0):

//
// Checks that the legacy front end accepts a source file that begins with the directive
// `#language slang remastered`, and that it reads `remastered` as a name for Slang 202c and not
// for an earlier language version. The file contains a loop of the form `for (x in sequence)`,
// which the legacy front end accepts only under the rules of Slang 202c or later, and the test
// expects no diagnostic.
//
// `language-directive-missing-return.slang` checks the same reading of `remastered` through
// another rule of Slang 202c. If a later change makes one of the two rules hold in every
// language version, the test that uses that rule no longer checks the reading, and the test
// that uses the other rule still does.
//

// The loop in `sum` is the construct that the legacy front end rejects under the rules of every
// language version before Slang 202c. The rest of the function gives the loop a sequence to
// visit and a use for the variable `value` that the loop declares.
func sum(values : int[4]) -> int
{
    var result : int = 0;
    for (value in values)
    {
        result += value;
    }
    return result;
}
