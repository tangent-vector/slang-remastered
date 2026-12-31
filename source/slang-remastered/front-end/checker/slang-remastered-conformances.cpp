// slang-remastered-conformances.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Checking Conformances
//
// A struct states each interface that it conforms to as a base of its bases clause,
// and collection gives each base a declaration of its own: a *conformance*. This file
// implements the analysis `ConformanceTarget`, which computes the proposition that a
// conformance states: that the type of the struct conforms to the interface that the
// base names.
//
// An interface is a contract with one parameter, which the source text does not
// write: its *conforming type*. A function of the interface that is called on an
// instance takes an instance of the conforming type, and the proposition of a
// conformance gives the conforming type its argument: the type of the struct.
//

namespace SlangRemastered
{

namespace
{

/// Is `value` a reference to an interface?
///
bool isReferenceToInterface(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::Interface;
}

} // namespace

AnalysisResult Checker::computeConformanceTarget(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::ConformanceTarget);
    const DeclBinding* binding = run.key.binding;

    // Collection creates a conformance for a base of a struct alone, in the member
    // scope of the struct. The bases clause stands before the body of the struct, so
    // its names are looked up from the scope around the members, which holds the
    // generic parameters of the struct when it has any.
    //
    const DeclContent* owner = binding->scope->owner;
    SLANG_ASSERT(owner->contentClass == DeclContentClass::Struct);
    CheckContext context;
    context.run = &run;
    context.scope = binding->scope->parent;
    context.tree = binding->tree;

    // The error value stands for the proposition of a conformance that we report, and
    // of one whose base or whose struct a diagnostic has already reported.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();
    const CSTTerm* baseTerm = static_cast<const CSTTerm*>(binding->syntaxNode);
    const Value* base = evaluateStaticTerm(context, baseTerm);
    if (isValueOfClass(base, ValueClass::ErrorValue))
        return result;
    const Value* conformingType = getSelfReference(context, owner->binding);
    if (doesTypeHaveError(conformingType))
        return result;

    // A struct has no base but an interface: the language has no inheritance of
    // structs. A generic interface is an interface only at its generic arguments.
    //
    if (!isReferenceToInterface(base))
    {
        StringBuilder textOfBase;
        appendValue(textOfBase, base);
        diagnose(
            context,
            Diagnostics::BaseOfStructMustBeInterface{
                .decl = owner->binding->name,
                .baseType = textOfBase.produceString(),
                .inheritanceDecl = getRangeOfNode(*context.tree, baseTerm)});
        return result;
    }

    result.value = m_values.getConformanceProposition(base, conformingType);
    return result;
}

} // namespace SlangRemastered
