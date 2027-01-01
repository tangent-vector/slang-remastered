//TEST:SIMPLE:
// confirming that the lexer handles comments correctly

// line comment

/* block comment
*/

/* block comments don't nest
   /*
*/

func f(f : float) -> float { return f; }