// slang-remastered-stage-attributes.h
#pragma once

///
/// This file declares how a caller of the front end learns what the attributes of an
/// entry point say about the pipeline stage that runs the entry point.
///
/// The checker gives an attribute no meaning yet, because no attribute has a declaration
/// that the checker could look up. The front end therefore recognizes the two attributes
/// of this file, `[shader(...)]` and `[numthreads(...)]`, by their names, and each of
/// their arguments must be a literal.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// What the attributes of an entry point say about the pipeline stage that runs it.
///
struct StageAttributes
{
    /// The name of the stage: the text of the string literal that is the argument of
    /// the attribute `[shader(...)]`, without its quotation marks.
    ///
    /// The name is empty when the entry point has no such attribute, or one whose
    /// argument `readStageAttributes` reported.
    ///
    UnownedStringSlice stageName;

    /// The range of the source text of the attribute `[shader(...)]`, when `stageName`
    /// is not empty.
    ///
    SourceRange rangeOfStageAttribute;

    /// Whether the entry point has an attribute `[numthreads(...)]` whose arguments
    /// `readStageAttributes` did not report.
    ///
    bool hasThreadGroupSize = false;

    /// The number of threads of a thread group along each of its three axes, which
    /// are the arguments of the attribute `[numthreads(...)]`, when
    /// `hasThreadGroupSize` is true.
    ///
    int32_t threadGroupSize[3] = {1, 1, 1};
};

/// Read the stage attributes of the entry point of `entryPoint`.
///
/// The function reports to `sink` an attribute `[shader(...)]` or `[numthreads(...)]`
/// that it cannot read: one with the wrong number of arguments, or with an argument
/// that is not a literal of the kind that the attribute takes. It reports a second
/// attribute of one name as well, and reads the first. It judges no other attribute,
/// and it does not judge whether the language has a stage of the name that it reads.
///
/// The leaf content of `entryPoint` must be an entry point.
///
StageAttributes readStageAttributes(const DeclBinding* entryPoint, DiagnosticSink* sink);

} // namespace SlangRemastered
