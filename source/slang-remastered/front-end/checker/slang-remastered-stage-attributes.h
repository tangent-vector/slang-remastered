// slang-remastered-stage-attributes.h
#pragma once

///
/// This file declares how a caller of the front end learns what the declaration of an
/// entry point says about the pipeline stage that runs the entry point, and what the
/// declaration of a parameter of an entry point says about where the value of the
/// parameter comes from.
///
/// No attribute has a declaration that the checker could look up, so the front end
/// recognizes the attributes of this file by their names, and each of their arguments
/// must be a literal:
///
/// - `[shader(...)]` and `[numthreads(...)]`, on an entry point
/// - `[SystemValue(...)]`, on a parameter of an entry point
///
/// `checkModule` does not read these attributes. A caller that needs what they say calls
/// `readStageAttributes` for an entry point of a module that `checkModule` has checked,
/// and `readSystemValueAttribute` for a parameter of such an entry point.
///
/// The file also declares `hasUniformRate`, which says whether a parameter of an entry
/// point has the rate modifier `@Uniform`. `checkModule` checks that modifier, and
/// records nothing about it in the facts of the module.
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

    /// The number of threads of a thread group along each of its axes. The arguments of
    /// the attribute `[numthreads(...)]` state the numbers in the order of the axes,
    /// and a thread group has one thread along an axis for which the attribute has no
    /// argument.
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
/// - `[numthreads(...)]`: one to three integer literals without a suffix, each with a
///   value from 1 to 2147483647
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

/// What the attribute `[SystemValue(...)]` of a parameter says.
///
/// A *system value* is a value that the pipeline gives to a stage, or takes from it,
/// and that the pipeline knows by a name: the identifier of the thread that runs a
/// compute entry point, for example. The attribute `[SystemValue("<name>")]` makes its
/// parameter stand for the system value of that name. A pipeline can have several
/// system values of one name, which an index tells apart, and `[SystemValue("<name>",
/// <index>)]` states the index.
///
/// Where a parameter has several such attributes, the first of them is the one that
/// counts.
///
struct SystemValueAttribute
{
    /// Whether the parameter has an attribute `[SystemValue(...)]`.
    ///
    bool hasAttribute = false;

    /// The range of the source text of the attribute. The range is empty when
    /// `hasAttribute` is false.
    ///
    SourceRange rangeOfAttribute;

    /// The name of the system value: the text of the string literal that is the first
    /// argument of the attribute, without its quotation marks.
    ///
    /// The name is empty when the parameter has no such attribute, and when
    /// `readSystemValueAttribute` could not read the arguments of the attribute.
    ///
    /// The slice refers to the spelling of a token of the module. It is valid for as
    /// long as the compile scope in which the module was checked.
    ///
    UnownedStringSlice name;

    /// Whether the attribute states an index, as its second argument.
    ///
    bool hasIndex = false;

    /// The index that the attribute states, or 0 when `hasIndex` is false.
    ///
    int32_t index = 0;
};

/// Read the attribute `[SystemValue(...)]` of the parameter that `bindingOfParameter`
/// declares.
///
/// The function can read these arguments of the attribute: one string literal that is
/// not empty and that has no escape, and after it at most one integer literal without a
/// suffix, with a value from 0 to 2147483647.
///
/// The function reports to `sink` an attribute whose arguments it cannot read. It also
/// reports each attribute `[SystemValue(...)]` after the first of the parameter, and
/// reads none of them. It does not judge whether a pipeline has a system value of the
/// name that it reads.
///
/// The content of `bindingOfParameter` must be a parameter.
///
SystemValueAttribute readSystemValueAttribute(
    const DeclBinding* bindingOfParameter,
    DiagnosticSink* sink);

/// Does the parameter that `bindingOfParameter` declares have the rate modifier
/// `@Uniform`?
///
/// A parameter of an entry point with that rate is a *uniform parameter*. The
/// application that runs a program supplies the value of a uniform parameter as it
/// supplies the value of a program parameter, and a uniform parameter is no input and
/// no output of a pipeline stage.
///
/// The content of `bindingOfParameter` must be a parameter.
///
bool hasUniformRate(const DeclBinding* bindingOfParameter);

} // namespace SlangRemastered
