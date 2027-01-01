//TEST:SIMPLE:

// Confirming that we can use a re-exported function

// `a` imports `b` (which defines `foo`) and re-exports it
import import_exported_a;

func bar(x : float) -> float { return foo(x); }