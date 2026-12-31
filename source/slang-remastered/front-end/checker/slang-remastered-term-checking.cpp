// slang-remastered-term-checking.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Checking Terms
//
// This file implements the part of the checker that finds the type that a term names.
// The grammar has one syntax for expressions and for types, so a term that must name a
// type can be a term of any form. The checker does not check such a term as it checks
// an expression, with `prepareTerm`. It evaluates the term, by the rules of this file.
//
// A *static value* is a value that the front end knows without running the program: a
// type, a module, or a reference to a declaration. The name has nothing to do with the
// modifier `static`. The checker finds the static value of the terms that need no
// generic of the core module: a name, a member of a module or of a type, a tuple, and
// a function type. The work has three parts:
//
// - `evaluateStaticTerm` finds the static value that a term denotes. It looks up each
//   name, and builds the reference to the declaration that the name finds.
// - `getReferenceFromInside` and `normalizeReference` build that reference in its one
//   normal form, so that two terms that name one declaration give one value.
// - `checkTypeTerm` tests that the value is a proper type, and reports what the term
//   denotes when it is not.
//
// Each of these functions returns the error value for a term that has an error, after
// it has reported the error, and reports nothing about a term whose part is the error
// value. One mistake in the source text therefore gives one diagnostic.
//

namespace SlangRemastered
{

namespace
{

/// Is `term` of a class with which no type is written, whatever the parts of the term
/// are?
///
/// A subscript term and a postfix operator term are of no such class: an array type
/// and an optional type are written with them.
///
bool isExpressionTerm(const CSTTerm* term)
{
    switch (term->nodeClass)
    {
    case CSTNodeClass::LiteralTerm:
    case CSTNodeClass::KeywordTerm:
    case CSTNodeClass::CallTerm:
    case CSTNodeClass::TryTerm:
    case CSTNodeClass::ThrowTerm:
    case CSTNodeClass::PrefixOperatorTerm:
    case CSTNodeClass::InfixTerm:
    case CSTNodeClass::ConditionalTerm:
    case CSTNodeClass::LambdaTerm:
        return true;
    default:
        return false;
    }
}

} // namespace

const Scope* getMemberScopeOfContainer(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return nullptr;
    const DeclBinding* binding = getBindingOfPath(value);

    // A reference to a generic declaration is not a reference to what the generic
    // wraps, so it has no members before it is specialized.
    //
    if (binding->content->contentClass == DeclContentClass::Generic)
        return nullptr;

    // The member scope of a property or of a subscript holds its accessors, which no
    // name refers to.
    //
    const DeclContent* content = binding->content;
    if (!getDeclContentClassInfo(content->contentClass).hasNamedMembers)
        return nullptr;
    return content->memberScope;
}

void appendDescriptionOfValue(StringBuilder& builder, const Value* value)
{
    // A reference to a declaration is named by the kind of the declaration and its
    // name. A reference to a generic declaration is named as the generic that it is,
    // and not as what the generic wraps.
    //
    if (isValueOfClass(value, ValueClass::Path))
    {
        const DeclBinding* binding = getBindingOfPath(value);
        builder << getDeclContentClassInfo(binding->content->contentClass).description;
        if (binding->name.getLength() != 0)
            builder << " '" << binding->name << "'";
        return;
    }

    switch (value->level)
    {
    case 0:
        builder << "a value";
        return;
    case 1:
        builder << "the type '";
        appendValue(builder, value);
        builder << "'";
        return;
    default:
        builder << "a kind";
        return;
    }
}

const Value* Checker::checkTypeTerm(const CheckContext& context, const CSTTerm* term)
{
    const Value* value = evaluateStaticTerm(context, term);
    if (isProperType(value))
        return value;

    StringBuilder whatWeGot;
    appendDescriptionOfValue(whatWeGot, value);
    diagnose(
        context,
        Diagnostics::ExpectedAType{
            .whatWeGot = whatWeGot.produceString(),
            .expr = getRangeOfNode(*context.tree, term)});
    return m_values.getErrorValue();
}

/// Does `value` denote a proper type: a type that a variable can have?
///
/// The error value stands in for a proper type, as it does for anything else.
///
bool Checker::isProperType(const Value* value) const
{
    if (value == m_values.getErrorValue())
        return true;
    if (value->level != 1)
        return false;

    // A reference to a declaration is a proper type when the declaration is a type
    // that has values of its own. An interface has none, a generic declaration is not
    // a type before it is specialized, and a pack of types is several types.
    //
    if (isValueOfClass(value, ValueClass::Path))
    {
        const DeclBinding* binding = getBindingOfPath(value);
        switch (binding->content->contentClass)
        {
        case DeclContentClass::Struct:
        case DeclContentClass::Enum:
        case DeclContentClass::AssociatedType:
        case DeclContentClass::GenericTypeParam:
            return true;
        default:
            return false;
        }
    }

    // Any other type stores its classifier, which is the kind of proper types when the
    // type is one.
    //
    return getStoredClassifier(value) == m_values.getKindOfProperTypes();
}

/// Get the static value that `term` denotes.
///
/// Returns the error value when `term` denotes no static value that the checker can
/// find, and has then reported why, unless the parser already reported the term.
///
const Value* Checker::evaluateStaticTerm(const CheckContext& context, const CSTTerm* term)
{
    // A term that the source text lacks is an `ErrorTerm`: the class `Term` is
    // abstract, so the tree holds no missing node in the place of a term.
    //
    SLANG_ASSERT(!term->hasFlag(CSTNodeFlag::IsMissing));

    switch (term->nodeClass)
    {
    case CSTNodeClass::NameTerm:
        return evaluateNameTerm(context, static_cast<const CSTNameTerm*>(term));

    case CSTNodeClass::MemberTerm:
        return evaluateMemberTerm(context, static_cast<const CSTMemberTerm*>(term));

    case CSTNodeClass::ParenthesizedTerm:
        return evaluateStaticTerm(context, static_cast<const CSTParenthesizedTerm*>(term)->term);

    // A tuple of types is a tuple type, and `checkTypeTerm` reports an element that is
    // no proper type.
    //
    case CSTNodeClass::TupleTerm:
        {
            auto tuple = static_cast<const CSTTupleTerm*>(term);
            List<const Value*> elementTypes;
            for (Index i = 0; i < tuple->elements.getCount(); i++)
                elementTypes.add(checkTypeTerm(context, tuple->elements[i]));
            return m_values.getTupleType(
                makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
        }

    case CSTNodeClass::FunctionTypeTerm:
        return evaluateFunctionTypeTerm(context, static_cast<const CSTFunctionTypeTerm*>(term));

    // A passing mode belongs to a parameter, and the code that checks the type of a
    // parameter takes the mode off before it checks the type. A mode that arrives here
    // stands somewhere else. We report it, and go on with the type that it stands
    // before.
    //
    case CSTNodeClass::PassingModeTerm:
        {
            auto passingModeTerm = static_cast<const CSTPassingModeTerm*>(term);
            diagnose(
                context,
                Diagnostics::PassingModeNotAllowed{
                    .passingMode = getRangeOfToken(*context.tree, passingModeTerm->passingMode)});
            return evaluateStaticTerm(context, passingModeTerm->type);
        }

    // The parser has reported an erroneous term.
    //
    case CSTNodeClass::ErrorTerm:
        return m_values.getErrorValue();

    default:
        break;
    }

    // Every other term is an expression, or a form of type that needs a generic of the
    // core module: an array, an optional, a pointer, a pack.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (isExpressionTerm(term))
    {
        diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = "an expression", .expr = range});
        return m_values.getErrorValue();
    }
    diagnoseNotSupportedYet(context, "a type of this form", range);
    return m_values.getErrorValue();
}

/// Get the static value that the name `term` denotes.
///
const Value* Checker::evaluateNameTerm(const CheckContext& context, const CSTNameTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (term->genericArguments)
    {
        diagnoseNotSupportedYet(context, "a generic argument list", range);
        return m_values.getErrorValue();
    }

    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);
    const LookupResult result = lookUpName(context.scope, name);
    switch (result.kind)
    {
    case LookupResultKind::NotFound:
        diagnose(context, Diagnostics::UndefinedIdentifier{.name = name, .location = range});
        return m_values.getErrorValue();

    case LookupResultKind::OneItem:
        return getReferenceFromInside(context, result.items[0].binding, range);

    // Several declarations have the name. Only a call, with its arguments, can choose
    // among overloaded declarations, and a term that is evaluated here is not the
    // callee of a call.
    //
    case LookupResultKind::OverloadSet:
    case LookupResultKind::Ambiguous:
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return m_values.getErrorValue();
    }
    SLANG_UNREACHABLE("a lookup result has no kind");
}

/// Get the static value that the member access `term` denotes.
///
const Value* Checker::evaluateMemberTerm(const CheckContext& context, const CSTMemberTerm* term)
{
    const Value* base = evaluateStaticTerm(context, term->base);
    if (base == m_values.getErrorValue())
        return base;

    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (term->genericArguments)
    {
        diagnoseNotSupportedYet(context, "a generic argument list", range);
        return m_values.getErrorValue();
    }

    // A member of a value of the program is a value of the program, and not a static
    // term.
    //
    if (base->level == 0)
    {
        diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = "an expression", .expr = range});
        return m_values.getErrorValue();
    }

    // The members that a name can find are the declarations in the member scope of a
    // module or of a type. A type parameter or an associated type has members through
    // the interfaces that it conforms to, which we do not look at yet, and no other
    // type has a member.
    //
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);
    const Scope* memberScope = getMemberScopeOfContainer(base);
    ConstArrayView<const DeclBinding*> members;
    if (memberScope)
        members = findBindingsWithName(*memberScope, name);
    if (members.getCount() == 0)
    {
        StringBuilder baseText;
        appendValue(baseText, base);
        diagnose(
            context,
            Diagnostics::NoMemberOfNameInType{
                .name = name,
                .type = baseText.produceString(),
                .expr = range});
        return m_values.getErrorValue();
    }
    if (members.getCount() > 1)
    {
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return m_values.getErrorValue();
    }

    // A declaration directly in the scope of a module has a direct reference as its
    // normal form, however a term reaches it. Any other member is reached through the
    // reference to its container.
    //
    const DeclBinding* member = members[0];
    if (memberScope->owner->contentClass == DeclContentClass::Module)
        return normalizeReference(context, m_values.getDirectDeclRef(member));
    return normalizeReference(context, m_values.getStaticMemberRef(base, member));
}

/// Get the function type that `term` denotes.
///
const Value* Checker::evaluateFunctionTypeTerm(
    const CheckContext& context,
    const CSTFunctionTypeTerm* term)
{
    // A function type writes its parameter types between parentheses, or writes one
    // parameter type without them.
    //
    List<FuncTypeParamDesc> params;
    if (term->parameterTypes)
    {
        const auto& types = term->parameterTypes->types;
        for (Index i = 0; i < types.getCount(); i++)
        {
            FuncTypeParamDesc param;
            param.type = checkParameterTypeTerm(context, types[i], param.passingMode);
            params.add(param);
        }
    }
    else if (term->parameterType)
    {
        FuncTypeParamDesc param;
        param.type = checkParameterTypeTerm(context, term->parameterType, param.passingMode);
        params.add(param);
    }

    // As for a declaration, a `throws` clause states the type of the errors.
    //
    const Value* errorType = nullptr;
    if (const CSTThrowsClause* throwsClause = findThrowsClause(term->effects))
        errorType = checkTypeTerm(context, throwsClause->errorType);

    const Value* resultType = checkTypeTerm(context, term->resultType);
    return m_values.getFuncType(
        makeConstArrayView(params.getBuffer(), params.getCount()),
        resultType,
        errorType);
}

/// Check `term` as the type of a parameter of a function type, and set
/// `outPassingMode` to the passing mode that the term states before the type.
///
const Value* Checker::checkParameterTypeTerm(
    const CheckContext& context,
    const CSTTerm* term,
    PassingMode& outPassingMode)
{
    return checkTypeTerm(context, takePassingModeOffTerm(*context.tree, term, outPassingMode));
}

const Value* Checker::getReferenceFromInside(
    const CheckContext& context,
    const DeclBinding* binding,
    SourceRange range)
{
    // The normal form of a reference is direct for a module, for a declaration
    // directly in the scope of a module, and for a parameter of any kind. Every other
    // declaration is a member of a declaration, and its reference goes through the
    // reference to that declaration.
    //
    const Scope* scope = binding->scope;
    if (!scope)
        return m_values.getDirectDeclRef(binding);

    // A local variable has a direct reference as well: it is declared in no
    // declaration that a reference could go through.
    //
    if (binding->content->contentClass == DeclContentClass::LocalBinding)
        return m_values.getDirectDeclRef(binding);
    const DeclContent* owner = scope->owner;
    if (owner->contentClass == DeclContentClass::Module || scope == owner->parameterScope)
        return normalizeReference(context, m_values.getDirectDeclRef(binding));

    // A member of a generic declaration is reached through the generic at its own
    // parameters, which is a specialization that we do not build yet.
    //
    const DeclBinding* ownerBinding = owner->binding;
    if (ownerBinding->content->contentClass == DeclContentClass::Generic)
    {
        diagnoseNotSupportedYet(context, "a reference to a member of a generic declaration", range);
        return m_values.getErrorValue();
    }

    const Value* base = getReferenceFromInside(context, ownerBinding, range);
    if (base == m_values.getErrorValue())
        return base;
    return normalizeReference(context, m_values.getStaticMemberRef(base, binding));
}

const Value* Checker::getTypeOfInstancesFromInside(
    const CheckContext& context,
    const DeclContent* owner,
    SourceRange range)
{
    // The instances of a generic type declaration have the type that is the generic at
    // its own parameters, which is a specialization that we do not build yet.
    //
    const DeclBinding* ownerBinding = owner->binding;
    if (ownerBinding->content->contentClass == DeclContentClass::Generic)
    {
        diagnoseNotSupportedYet(context, "a member of a generic declaration", range);
        return m_values.getErrorValue();
    }
    return getReferenceFromInside(context, ownerBinding, range);
}

/// Get the normal form of `path`, a reference to a declaration.
///
const Value* Checker::normalizeReference(const CheckContext& context, const Value* path)
{
    // A type alias is another name for a type, and the type is the normal form of a
    // reference to the alias. A generic alias names a type only once it is
    // specialized.
    //
    const DeclBinding* binding = getBindingOfPath(path);
    if (binding->content->contentClass == DeclContentClass::TypeAlias)
        return requireFact(context.run, Analysis::Signature, binding).value;
    return path;
}

} // namespace SlangRemastered
