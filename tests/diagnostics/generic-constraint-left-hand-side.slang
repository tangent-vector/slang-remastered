//TEST:SIMPLE(diag=diag):

// Check that we can issue diagnostic on invalid left hand side of a type constraint.

func f<T>() where int : IInteger
//diag:           ^^^ type 'int' is not a valid left hand side of a type constraint
{}
