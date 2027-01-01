//TEST:SIMPLE: -Itests/front-end/subdir

// Confirming import lookup via search paths work

import import_subdir_a;

// Should realize it's the same thing
import subdir.import_subdir_a;

func bar(x : float) -> float { return foo(x); }
