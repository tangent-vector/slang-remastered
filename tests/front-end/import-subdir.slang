//TEST:SIMPLE:

// Confirming that we can use "dot notation" to import via a subdirectory

import subdir.import_subdir_a;

func bar(x : float) -> float { return foo(x); }