// invokes-fiddle-macro.h

//
// This file is the input of the test `slang-remastered-fiddle-rejects-macro`, which
// `../CMakeLists.txt` registers, and no target compiles it.
//
// The declaration below invokes the macro with which a declaration of the legacy front
// end asks the `slang-fiddle` tool to scrape it, and the file includes its generated
// file, as the tool requires of a file that it scrapes. The tool therefore accepts the
// file when it scrapes. The test checks that the tool reports an error for the file when
// it runs with the options that generate the code of the remastered front end.
//

#include "invokes-fiddle-macro.h.fiddle"

FIDDLE()
struct ScrapedStruct
{
    FIDDLE(...)
};
