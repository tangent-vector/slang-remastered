// slang-remastered-decl-dump.h
#pragma once

///
/// This file declares the dump of the declarations of a module: a rendering of a
/// binding, of every binding beneath it, and optionally of the facts about them, as
/// text, for a person who is debugging the checker and for a test that states the
/// declarations that it expects.
///

#include "slang-remastered/front-end/hir/slang-remastered-analyses.h"

namespace SlangRemastered
{

/// What a dump of a binding shows, and how it is laid out.
///
struct DeclDumpOptions
{
    /// Does the dump put each binding of a scope on a line of its own?
    ///
    /// Without this option the dump of a binding is one line.
    ///
    bool shouldBreakLines = false;

    /// The analysis tables whose facts the dump writes with each declaration, or null
    /// for a dump without facts.
    ///
    const AnalysisTables* analyses = nullptr;
};

/// Append a dump of `binding`, and of the bindings beneath it, to `builder`.
///
/// The dump of a binding is the dump of its content between parentheses. The dump of a
/// content is the name of its class, and then the following parts, each after a space
/// and only when the content has it:
///
/// - `name:` and the name of the binding, when the content is the content of a binding
///   that has a name
/// - For each analysis that the class of the content has, and each fact of the
///   analysis about the declaration, the name of the analysis, a `:`, and the fact
///   between braces, as `appendValue` or `appendBodyNode` writes it, when
///   `DeclDumpOptions::analyses` holds the fact and the fact is a value or a body node.
///   The facts of `Satisfaction` about a conformance stand in the order of the
///   requirements of its interface.
/// - `parameters:` and the dumps of the bindings of the parameter scope, between square
///   brackets, with a space between two of them
/// - `members:` and the dumps of the bindings of the member scope, in the same form
/// - `inner:` and the dump of the content that a generic content wraps, between
///   parentheses
///
/// The dump leaves out a scope without bindings, so
/// `(Generic name:f parameters:[(GenericTypeParam name:T)] inner:(Func))` is the dump
/// of a generic function without parameters.
///
/// With `DeclDumpOptions::shouldBreakLines`, each binding of a scope begins a line, and
/// is indented by two spaces more than the binding that the scope belongs to.
///
/// `binding` must not be null.
///
void dumpDeclBinding(
    const DeclBinding* binding,
    const DeclDumpOptions& options,
    StringBuilder& builder);

} // namespace SlangRemastered
