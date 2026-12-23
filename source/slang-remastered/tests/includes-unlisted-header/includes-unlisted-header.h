// includes-unlisted-header.h
#pragma once

//
// This file is the input of the two tests whose names end in
// `-check-of-uses-reports-unlisted-header`, which `../../CMakeLists.txt` registers, and
// no target compiles it.
//
// This file includes a header by a path from the include directory `source`. Neither the
// list of the headers that the remastered front end may include nor the list for its unit
// tests, which are in the same `CMakeLists.txt`, has an entry for the header. Each test
// checks that the script `extras/check-remastered-front-end-uses.py` reports the include
// when it runs with one of the lists and the include directories of the matching target.
//

#include "compiler-core/slang-lexer.h"
