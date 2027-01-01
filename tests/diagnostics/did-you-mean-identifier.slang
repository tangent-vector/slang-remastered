// Test for issue #9124: an undefined identifier that is a close misspelling of
// an in-scope name produces a "did you mean ...?" suggestion note.
//
// This test runs in exhaustive mode: every emitted diagnostic must be
// annotated. That is what enforces the *negative* cases below — if a spurious
// "did you mean" note were ever produced (e.g. if a future change dropped the
// min-length guard, raised the distance cap, or removed the core-module
// filter), it would be an unannotated diagnostic and fail the test.

//TEST:SIMPLE(diag=CHECK):-target spirv

func closeMatch(myVariable : float) -> float
{
    return myVariabl;
//CHECK:   ^^^^^^^^^ undefined identifier
//CHECK:   ^^^^^^^^^ undefined identifier 'myVariabl'.
//CHECK:   ^^^^^^^^^ did you mean 'myVariable'?
}

// A name with no nearby candidate must NOT produce a suggestion note.
func noMatch() -> float
{
    return zzzzqqq;
//CHECK:   ^^^^^^^ undefined identifier
//CHECK:   ^^^^^^^ undefined identifier 'zzzzqqq'.
}

// Min-length threshold: identifiers shorter than 3 chars never get a
// suggestion, even when an in-scope candidate is one edit away (`ab` vs `ax`).
func tooShort(ax : float) -> float
{
    return ab;
//CHECK:   ^^ undefined identifier
//CHECK:   ^^ undefined identifier 'ab'.
}

// Min-length boundary the other side: a 3-char target is long enough, so a
// 1-edit candidate (`abz` vs `abc`) IS suggested.
func minLenOk(abc : float) -> float
{
    return abz;
//CHECK:   ^^^ undefined identifier
//CHECK:   ^^^ undefined identifier 'abz'.
//CHECK:   ^^^ did you mean 'abc'?
}

// Case-insensitive matching end-to-end: a typo differing only in case from an
// in-scope name is suggested.
func caseInsensitive(myValue : float) -> float
{
    return MYVALUE;
//CHECK:   ^^^^^^^ undefined identifier
//CHECK:   ^^^^^^^ undefined identifier 'MYVALUE'.
//CHECK:   ^^^^^^^ did you mean 'myValue'?
}

// Distance-cap boundary. For a 6-char target the cap is
// min(3, max(1, 6/3)) = 2. A candidate at distance 2 is suggested.
func atCap(abcdef : float) -> float
{
    // `abXYef` -> `abcdef` is distance 2 (c,d substituted) == maxDistance.
    return abXYef;
//CHECK:   ^^^^^^ undefined identifier
//CHECK:   ^^^^^^ undefined identifier 'abXYef'.
//CHECK:   ^^^^^^ did you mean 'abcdef'?
}

// One past the cap: distance 3 on the same 6-char target must NOT suggest.
func overCap(abcdef : float) -> float
{
    // `abXYZf` -> `abcdef` is distance 3 (c,d,e substituted) > maxDistance.
    return abXYZf;
//CHECK:   ^^^^^^ undefined identifier
//CHECK:   ^^^^^^ undefined identifier 'abXYZf'.
}

// Core-module exclusion: a typo of a builtin type name must not be suggested,
// since core-module declarations are deliberately excluded.
func coreExcluded() -> float
{
    return flota;
//CHECK:   ^^^^^ undefined identifier
//CHECK:   ^^^^^ undefined identifier 'flota'.
}

// Tie-break suppression: when two distinctly-named in-scope candidates are
// equally close to the typo, the winner would depend on scope/import order, so
// no suggestion is offered. Here both `abcd` and `abce` are at distance 1 from
// `abcf`.
func ambiguous(abcd : float, abce : float) -> float
{
    return abcf;
//CHECK:   ^^^^ undefined identifier
//CHECK:   ^^^^ undefined identifier 'abcf'.
}

// Same-name overloads are NOT ambiguous: both `overloaded` decls would print the
// identical suggestion, so the deduped candidate set has one name and the
// suggestion is still offered.
func overloaded(x : int) -> int { return x; }
func overloaded(x : float) -> int { return 0; }
func sameNameOverloads() -> int
{
    return overloade;
//CHECK:   ^^^^^^^^^ undefined identifier
//CHECK:   ^^^^^^^^^ undefined identifier 'overloade'.
//CHECK:   ^^^^^^^^^ did you mean 'overloaded'?
}

// A field of the enclosing struct IS in the lexical scope of its methods, so a
// bare typo of it inside the method body is suggested. (Members reached only
// through member-access — e.g. on another value — are not searched; see the
// function comment in slang-check-expr.cpp.)
struct Holder
{
    var lengthField : float;
    func compute() -> float
    {
        return lengthFiel;
//CHECK:       ^^^^^^^^^^ undefined identifier
//CHECK:       ^^^^^^^^^^ undefined identifier 'lengthFiel'.
//CHECK:       ^^^^^^^^^^ did you mean 'lengthField'?
    }
}
