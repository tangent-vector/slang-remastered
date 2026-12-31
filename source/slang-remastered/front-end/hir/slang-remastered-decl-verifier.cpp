// slang-remastered-decl-verifier.cpp
#include "slang-remastered/front-end/hir/slang-remastered-decl-verifier.h"

#include "slang-remastered/front-end/hir/slang-remastered-class-hierarchy.h"

//
// This file implements the verifier of the declarations of a module. The verifier is
// one walk from the binding of the module over every content, scope and binding beneath
// it. The walk stops at the first property that it finds broken, so each function of
// the walk returns whether everything that it looked at is sound.
//

namespace SlangRemastered
{

namespace
{

/// What a binding that the verifier looks at is: the binding of the module, or the
/// binding of a declaration beneath it.
///
enum class BindingRole
{
    Module,
    Member,
};

/// The walk that verifies the declarations of one module.
///
class DeclVerifier
{
public:
    explicit DeclVerifier(StringBuilder& outProblem)
        : m_outProblem(outProblem)
    {
    }

    /// Verify `binding`, which has the role `role`, its content, and everything beneath
    /// them.
    ///
    bool verifyBinding(const DeclBinding* binding, BindingRole role)
    {
        const bool isModule = role == BindingRole::Module;
        if (!binding->content)
            return fail(binding, "the binding has no content");
        if (!binding->tree || !binding->syntaxNode)
            return fail(binding, "the binding lacks its syntax tree or its syntax node");
        if ((binding->nameToken != kNoToken) != (binding->name.getLength() != 0))
            return fail(binding, "the binding has a name without a name token, or the reverse");

        // A module is the one declaration that no scope holds.
        //
        const DeclContentClass contentClass = binding->content->contentClass;
        if (isModule != (binding->scope == nullptr))
            return fail(
                binding,
                "the binding of a module has a scope, or another binding has none");
        if (isModule != (contentClass == DeclContentClass::Module))
            return fail(
                binding,
                "the content of a binding of a module is not of the class Module, or the reverse");

        return verifyContent(binding->content, binding);
    }

private:
    /// Verify `content`, which `binding` holds as its content or as the content that
    /// its generic content wraps, and everything beneath `content`.
    ///
    bool verifyContent(const DeclContent* content, const DeclBinding* binding)
    {
        if (content->contentClass >= DeclContentClass::Count)
            return fail(binding, "a content has no content class");
        const DeclContentClassInfo& classInfo = getDeclContentClassInfo(content->contentClass);
        if (classInfo.isAbstract)
            return fail(binding, "a content has an abstract class");
        if (content->binding != binding)
            return fail(binding, "a content does not name the binding that it belongs to");

        // The schema says which scopes a content of the class holds.
        //
        if (classInfo.hasParameterScope != (content->parameterScope != nullptr))
            return fail(
                binding,
                "a content has a parameter scope that its class lacks, or the reverse");
        if (classInfo.hasMemberScope != (content->memberScope != nullptr))
            return fail(
                binding,
                "a content has a member scope that its class lacks, or the reverse");
        if (content->parameterScope && !verifyScope(content->parameterScope, content))
            return false;
        if (content->parameterScope && !verifyBindingsOfParameterScope(content))
            return false;
        if (content->memberScope && !verifyScope(content->memberScope, content))
            return false;
        if (!verifyConformanceRequirementsOfInterface(content))
            return false;

        // Only a generic content wraps a content, and a declaration has at most one
        // generic parameters clause, so the content that it wraps is not generic.
        //
        const bool isGeneric = content->contentClass == DeclContentClass::Generic;
        if (isGeneric != (content->innerContent != nullptr))
            return fail(
                binding,
                "a generic content wraps no content, or another content wraps one");
        if (!isGeneric)
            return true;
        if (content->innerContent->contentClass == DeclContentClass::Generic)
            return fail(binding, "a generic content wraps a generic content");
        return verifyContent(content->innerContent, binding);
    }

    /// Verify, when `content` is the content of an interface, that each conformance
    /// requirement of the interface stands at a position that says which declaration
    /// states it: before every binding of another class in the member scope, or
    /// right after an associated type or after another conformance requirement that
    /// follows an associated type. `isConformanceRequirementOfBaseOfInterface`,
    /// `getAssociatedTypeOfConformanceRequirement` and
    /// `getConformanceRequirementsOfAssociatedType` tell from that position whether
    /// a base of the interface or a base of an associated type states a
    /// requirement. The function does not compare the position with the base term
    /// that is the node of the requirement.
    /// `verifyScope` must have accepted the member scope of `content`.
    ///
    bool verifyConformanceRequirementsOfInterface(const DeclContent* content)
    {
        if (content->contentClass != DeclContentClass::Interface)
            return true;
        bool canConformanceRequirementFollow = true;
        for (const DeclBinding* requirement : content->memberScope->bindings)
        {
            switch (requirement->content->contentClass)
            {
            case DeclContentClass::AssociatedType:
                canConformanceRequirementFollow = true;
                break;

            case DeclContentClass::ConformanceRequirement:
                if (!canConformanceRequirementFollow)
                    return fail(
                        requirement,
                        "a conformance requirement stands neither before every member of its "
                        "interface nor right after an associated type or another conformance "
                        "requirement");
                break;

            default:
                canConformanceRequirementFollow = false;
                break;
            }
        }
        return true;
    }

    /// Verify what the parameter scope of `content` holds, for the two classes of
    /// content whose parameter scope holds bindings that the source text does not
    /// declare as parameters. `verifyScope` must have accepted the scope.
    ///
    bool verifyBindingsOfParameterScope(const DeclContent* content)
    {
        const ConstArrayView<const DeclBinding*> parameters = content->parameterScope->bindings;

        // The parameter scope of an interface holds its conforming type and its self
        // witness, and nothing else: the generic parameters of a generic interface are
        // in the scope of the generic content around it.
        //
        if (content->contentClass == DeclContentClass::Interface)
        {
            if (parameters.getCount() != 2)
                return fail(
                    content->binding,
                    "the parameter scope of an interface does not hold two bindings");
            if (parameters[0]->content->contentClass != DeclContentClass::ConformingTypeParam)
                return fail(
                    content->binding,
                    "the parameter scope of an interface does not begin with a conforming type");
            if (parameters[1]->content->contentClass != DeclContentClass::WitnessParam)
                return fail(
                    content->binding,
                    "the parameter scope of an interface does not end with a self witness "
                    "parameter");
            return true;
        }
        if (content->contentClass != DeclContentClass::Generic)
            return true;

        // The witness parameters of a generic content stand after its declared
        // parameters, which is how `getDeclaredParamsOfGeneric` tells the two apart.
        // Each of the first of them came from the clause in which one type parameter
        // of the scope states its constraint, which is how a type parameter and its
        // witness parameter find each other. The witness parameters of the `where`
        // clauses follow those.
        //
        Index indexOfParameter = 0;
        while (indexOfParameter < parameters.getCount())
        {
            const DeclBinding* parameter = parameters[indexOfParameter];
            if (parameter->content->contentClass == DeclContentClass::WitnessParam)
                break;
            indexOfParameter++;
        }
        while (indexOfParameter < parameters.getCount())
        {
            const DeclBinding* parameter = parameters[indexOfParameter];
            if (parameter->content->contentClass != DeclContentClass::WitnessParam)
                return fail(parameter, "a declared parameter stands after a witness parameter");
            if (isWitnessParamOfWhereClause(parameter))
                break;
            if (countTypeParamsThatStateConstraint(parameters, parameter->syntaxNode) != 1)
                return fail(
                    content->binding,
                    "the node of a witness parameter is neither a `where` clause nor the "
                    "constraint of exactly one type parameter of its scope");
            indexOfParameter++;
        }

        // Each `where` clause of the declaration that states a conformance
        // proposition has a witness parameter, and those parameters stand in the
        // order of their clauses, so the rest of the scope has to be exactly the
        // witness parameters of those clauses.
        //
        const CSTList<CSTRequirementClause> clauses =
            getRequirementClausesOfDeclaration(content->binding->syntaxNode);
        for (Index i = 0; i < clauses.getCount(); i++)
        {
            if (!doesClauseStateConformanceProposition(clauses[i]))
                continue;
            if (indexOfParameter == parameters.getCount())
                return fail(
                    content->binding,
                    "a `where` clause that states a conformance proposition has no witness "
                    "parameter");
            if (parameters[indexOfParameter]->syntaxNode != clauses[i])
                return fail(
                    parameters[indexOfParameter],
                    "the witness parameters of the `where` clauses do not stand in the order "
                    "of the clauses that state a conformance proposition");
            indexOfParameter++;
        }
        if (indexOfParameter != parameters.getCount())
            return fail(
                parameters[indexOfParameter],
                "a binding stands after the witness parameters of the `where` clauses");
        return true;
    }

    /// Count the type parameters among `parameters` whose type ascription clause is
    /// `clause`.
    ///
    static Index countTypeParamsThatStateConstraint(
        ConstArrayView<const DeclBinding*> parameters,
        const CSTNode* clause)
    {
        Index count = 0;
        for (const DeclBinding* parameter : parameters)
        {
            if (parameter->content->contentClass != DeclContentClass::GenericTypeParam)
                continue;
            auto typeParameter = as<CSTGenericTypeParameter>(parameter->syntaxNode);
            if (!typeParameter)
                continue;
            if (typeParameter->typeAscription == clause)
                count++;
        }
        return count;
    }

    /// Verify `scope`, which the content `owner` holds, and every binding of the scope.
    ///
    bool verifyScope(const Scope* scope, const DeclContent* owner)
    {
        if (scope->owner != owner)
            return fail(owner->binding, "the owner of a scope is not the content that holds it");

        // Nothing surrounds a module, and something surrounds every other declaration.
        //
        const bool isMemberScopeOfModule = owner->contentClass == DeclContentClass::Module;
        if (isMemberScopeOfModule != (scope->parent == nullptr))
            return fail(
                owner->binding,
                "a scope lacks its parent, or the scope of a module has one");

        Index namedBindingCount = 0;
        Dictionary<const DeclBinding*, Index> indicesOfBindings;
        for (Index i = 0; i < scope->bindings.getCount(); i++)
        {
            const DeclBinding* binding = scope->bindings[i];
            if (binding->scope != scope)
                return fail(binding, "a binding does not name the scope that holds it");
            if (!verifyBinding(binding, BindingRole::Member))
                return false;
            if (binding->name.getLength() != 0)
                namedBindingCount++;
            indicesOfBindings[binding] = i;
        }

        // The list by name holds the named bindings of the scope, each once, in the
        // order of their names, with the bindings of one name in the order of
        // `bindings`. We check that the list has as many entries as the scope has
        // named bindings, that each entry is a named binding of the scope, and that
        // each entry stands after the entry before it in that order. No binding can
        // then stand in the list twice, so the list leaves none out.
        //
        const ConstArrayView<const DeclBinding*> bindingsByName = scope->bindingsByName;
        if (bindingsByName.getCount() != namedBindingCount)
            return fail(
                owner->binding,
                "the list by name of a scope has the wrong number of bindings");
        for (Index i = 0; i < bindingsByName.getCount(); i++)
        {
            const DeclBinding* binding = bindingsByName[i];
            if (binding->scope != scope || binding->name.getLength() == 0)
                return fail(
                    owner->binding,
                    "the list by name of a scope holds a binding that is not a named binding of "
                    "the scope");
            if (i == 0)
                continue;
            const DeclBinding* bindingBefore = bindingsByName[i - 1];
            const int orderOfNames = compare(bindingBefore->name, binding->name);
            if (orderOfNames > 0)
                return fail(
                    owner->binding,
                    "the list by name of a scope is not in the order of the names");
            if (orderOfNames == 0 &&
                indicesOfBindings.getValue(bindingBefore) >= indicesOfBindings.getValue(binding))
                return fail(
                    owner->binding,
                    "the list by name of a scope holds two bindings of one name out of their "
                    "order in the scope");
        }

        // Only the member scope of a module imports a scope.
        //
        if (!isMemberScopeOfModule && scope->importedScopes.getCount() != 0)
            return fail(
                owner->binding,
                "a scope that is not the member scope of a module imports a scope");
        return true;
    }

    /// Describe a broken property of `binding`, or of something that belongs to it, as
    /// `problem`, and return `false`.
    ///
    bool fail(const DeclBinding* binding, const char* problem)
    {
        m_outProblem << problem;
        if (binding->name.getLength() != 0)
            m_outProblem << ", at the declaration with the name `" << binding->name << "`";
        return false;
    }

    StringBuilder& m_outProblem;
};

} // namespace

bool verifyDeclarations(const DeclBinding* moduleBinding, StringBuilder& outProblem)
{
    DeclVerifier verifier(outProblem);
    return verifier.verifyBinding(moduleBinding, BindingRole::Module);
}

} // namespace SlangRemastered
