// slang-fiddle-options.h
#pragma once

#include "slang-fiddle-diagnostics.h"

#ifdef _MSC_VER
#include <stdlib.h>
#endif

namespace fiddle
{
using namespace Slang;

//

struct Options
{
public:
    static const char* expectArg(char const* const*& cursor, char const* const* end)
    {
        if (cursor != end)
            return *cursor++;
        return nullptr;
    }

    void parse(DiagnosticSink& sink, int argc, char const* const* argv)
    {
        auto argCursor = argv++;
        auto argEnd = argCursor + argc;

        if (argCursor != argEnd)
        {
            appName = *argCursor++;
        }

        while (argCursor != argEnd)
        {
            UnownedTerminatedStringSlice arg = *argCursor++;
            if (arg[0] != '-')
            {
                inputPaths.add(String(arg));
                continue;
            }

            if (arg == UnownedTerminatedStringSlice("-i"))
            {
                inputPathPrefix = expectArg(argCursor, argEnd);
            }
            else if (arg == UnownedTerminatedStringSlice("-o"))
            {
                outputPathPrefix = expectArg(argCursor, argEnd);
            }
            else if (arg == UnownedTerminatedStringSlice("--templates-only"))
            {
                shouldEvaluateTemplatesOnly = true;
            }
            else
            {
                sink.diagnose(SourceLoc(), Diagnostics::unknownOption, arg);
            }
        }
    }

    String appName = "slang-fiddle";
    String inputPathPrefix = "";
    String outputPathPrefix = "";

    /// Whether Fiddle should evaluate text templates without scraping its input files.
    ///
    /// `parse()` sets this field when the command line holds the
    /// `--templates-only` option. With that option, a run does not scrape
    /// its input files, and each appearance of the name `FIDDLE` outside of
    /// a template marker in an input file is an error. The `README.md` of
    /// the tool defines those terms.
    ///
    bool shouldEvaluateTemplatesOnly = false;

    List<String> inputPaths;
};
} // namespace fiddle
