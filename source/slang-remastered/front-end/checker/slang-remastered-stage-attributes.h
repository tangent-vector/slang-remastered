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
/// `checkModule` does not read these attributes. A caller that needs what they say calls
/// `readStageAttributes` for an entry point of a module that `checkModule` has checked.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// The number of axes of a thread group.
///
const Index kThreadGroupAxisCount = 3;

/// What the attributes of an entry point say about the pipeline stage that runs it.
///
/// The _stage attributes_ of an entry point are its attributes `[shader(...)]` and
/// `[numthreads(...)]`. Where the entry point has several attributes of one of the two
/// names, the first of them is the one that counts.
///
struct StageAttributes
{
    /// Whether the entry point has an attribute `[shader(...)]`.
    ///
    bool hasShaderAttribute = false;

    /// The range of the source text of the attribute `[shader(...)]`. The range is
    /// empty when `hasShaderAttribute` is false.
    ///
    SourceRange rangeOfShaderAttribute;

    /// The name of the stage: the text of the string literal that is the argument of
    /// the attribute `[shader(...)]`, without its quotation marks.
    ///
    /// The name is empty when the entry point has no such attribute, and when
    /// `readStageAttributes` could not read the arguments of the attribute.
    ///
    /// The slice refers to the spelling of a token of the module. It is valid for as
    /// long as the compile scope in which the module was checked.
    ///
    UnownedStringSlice stageName;

    /// Whether the entry point has an attribute `[numthreads(...)]` whose arguments
    /// `readStageAttributes` could read.
    ///
    bool hasThreadGroupSize = false;

    /// The number of threads of a thread group along each of its axes, which are the
    /// arguments of the attribute `[numthreads(...)]`.
    ///
    /// Each number is 0, which is the size of no thread group, when
    /// `hasThreadGroupSize` is false.
    ///
    int32_t threadGroupSize[kThreadGroupAxisCount] = {0, 0, 0};
};

/// Read the stage attributes of the entry point that `bindingOfEntryPoint` declares.
///
/// The function can read these arguments of a stage attribute:
///
/// - `[shader(...)]`: one string literal that is not empty and that has no escape
/// - `[numthreads(...)]`: three integer literals without a suffix, each with a value
///   from 1 to 2147483647
///
/// The function reports to `sink` a stage attribute whose arguments it cannot read. It
/// also reports each attribute `[shader(...)]` after the first of the entry point, and
/// each attribute `[numthreads(...)]` after the first, and reads none of them. It judges
/// no other attribute, and it does not judge whether the language has a stage of the
/// name that it reads.
///
/// The leaf content of `bindingOfEntryPoint` must be an entry point.
///
StageAttributes readStageAttributes(const DeclBinding* bindingOfEntryPoint, DiagnosticSink* sink);

} // namespace SlangRemastered
