// slang-remastered-decl-verifier.cpp
#include "slang-remastered/front-end/hir/slang-remastered-decl-verifier.h"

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

/// The walk that verifies the declarations of one module.
///
class DeclVerifier
{
public:
    explicit DeclVerifier(StringBuilder& outProblem)
        : m_outProblem(outProblem)
    {
    }

    /// Verify `binding`, its content, and everything beneath them. `binding` is the
    /// binding of a module exactly when `isModule` is `true`.
    ///
    bool verifyBinding(const DeclBinding* binding, bool isModule)
    {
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
        if (content->memberScope && !verifyScope(content->memberScope, content))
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

        for (const DeclBinding* binding : scope->bindings)
        {
            if (binding->scope != scope)
                return fail(binding, "a binding does not name the scope that holds it");
            if (!verifyBinding(binding, false))
                return false;
        }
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
    return verifier.verifyBinding(moduleBinding, true);
}

} // namespace SlangRemastered
