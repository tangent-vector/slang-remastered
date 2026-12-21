"""The entry point of `run-tests`.

```
python tools/run-tests/run-tests.py [options] [prefix ...]
```

`README.md` in this directory describes the options and the report.
"""

import sys

from runner import main

sys.exit(main(sys.argv[1:]))
