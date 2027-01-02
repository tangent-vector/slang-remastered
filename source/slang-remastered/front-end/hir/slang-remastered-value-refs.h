// slang-remastered-value-refs.h
#pragma once

///
/// This file declares *typed references* to the values of the HIR.
///
/// A `const Value*` can point to a value of any sort: a type, a constant, a path to a
/// function. A function that takes one cannot say in its signature which sort it
/// requires, and code that holds one has to test what it holds before each use. A typed
/// reference states the sort in its C++ type, so that code tests a value once, and
/// passes on the fact that the test established together with the value.
///
/// A *semantic category* is a set of values that code can require, such as the proper
/// types, or the paths to a generic declaration. A category is a C++ type without
/// instances that declares two things:
///
/// - `static bool contains(const Value* value)` says whether `value` belongs to the
///   category.
/// - `Parent` names a category that contains every value of the category. The category
///   `AnyValue` contains every value, and is the one category without a `Parent`.
///
/// A `ValueRef<C>` is a pointer to a value of the category `C`, or null:
///
/// - `as<C>(value)` gives a reference to `value` when `value` belongs to `C`, and a
///   null reference when it does not.
/// - `cast<C>(value)` gives a reference to `value`, which must belong to `C`.
/// - A `ValueRef<C>` converts to `const Value*`, and to a `ValueRef` of `C::Parent` and
///   of each category that the chain of `Parent` leads to.
///
/// There are two sorts of category:
///
/// - A *category by classifier*, such as `ProperType`, holds the values that one
///   classifier classifies. Such a value can be of any value class: a struct, a tuple
///   type and a generic type parameter are each a proper type. The error value belongs
///   to every category by classifier, because it stands in for a value of whatever
///   classifier is needed where it stands.
/// - A *category of paths* holds the paths that reach a content of one content class.
///   The category of the content class `Struct` is `StructDeclContent`, and
///   `DeclRef<StructDeclContent>` is a reference to a path of that category. The error
///   value belongs to no category of paths, because it refers to no declaration.
///
/// A membership test reads the value alone. The classifier of a path to a variable or
/// to a function follows from facts that an analysis computes, so no category here is
/// about such a classifier.
///

#include "slang-remastered/front-end/hir/slang-remastered-values.h"

namespace SlangRemastered
{

/// The category of every value.
///
struct AnyValue
{
    static bool contains(const Value*) { return true; }
};

/// A reference to a value of the semantic category `C`, or a null reference.
///
template<typename C>
class ValueRef : public ValueRef<typename C::Parent>
{
public:
    /// Create a null reference.
    ///
    ValueRef() = default;

    /// Create a reference to `value`, which must belong to `C` when it is not null.
    ///
    explicit ValueRef(const Value* value)
        : ValueRef<typename C::Parent>(value)
    {
        if (value)
            SLANG_ASSERT(C::contains(value));
    }
};

/// A reference to a value of any sort, or a null reference.
///
/// Every other `ValueRef` derives from this class, which holds the pointer.
///
template<>
class ValueRef<AnyValue>
{
public:
    ValueRef() = default;

    explicit ValueRef(const Value* value)
        : m_value(value)
    {
    }

    /// Get the value that the reference refers to, or null for a null reference.
    ///
    const Value* get() const { return m_value; }

    operator const Value*() const { return m_value; }

    const Value* operator->() const { return m_value; }

private:
    const Value* m_value = nullptr;
};

/// Get a reference to `value` as a value of the category `C`, or a null reference when
/// `value` does not belong to `C`.
///
/// `value` must not be null.
///
template<typename C>
ValueRef<C> as(const Value* value)
{
    if (!C::contains(value))
        return ValueRef<C>();
    return ValueRef<C>(value);
}

/// Get a reference to `value` as a value of the category `C`.
///
/// `value` must not be null, and must belong to `C`.
///
template<typename C>
ValueRef<C> cast(const Value* value)
{
    SLANG_ASSERT(value);
    return ValueRef<C>(value);
}

//
// ## Categories by Classifier
//

/// The *proper types*: the types that a variable can have, which the kind of proper
/// types classifies, and the error value.
///
/// A path is a proper type when it reaches a struct, an enum, an associated type, a
/// generic type parameter, or the conforming type of an interface. A path to a generic
/// declaration is no type before it states generic arguments, an interface has no
/// values of its own, and a pack of types is several types.
///
struct ProperType
{
    using Parent = AnyValue;
    static bool contains(const Value* value);
};

/// The *interfaces*: the paths that reach the content of an interface declaration,
/// which the kind of interfaces classifies, and the error value.
///
/// A path to a generic interface without its generic arguments reaches a generic
/// content, and is no interface.
///
struct Interface
{
    using Parent = AnyValue;
    static bool contains(const Value* value);
};

/// The *kinds*: the values of the level 2, which classify types, interfaces and
/// propositions, and the error value.
///
struct Kind
{
    using Parent = AnyValue;
    static bool contains(const Value* value);
};

//
// ## Categories of Paths
//

/// Is `value` a path that reaches a content of the class `contentClass`, or of a class
/// that `contentClass` contains?
///
/// A path with generic arguments reaches what the generic declaration wraps, and a path
/// to a generic declaration without them reaches its generic content, as
/// `getContentOfPath` describes.
///
bool isPathToContentOfClass(const Value* value, DeclContentClass contentClass);

/// The category of every path.
///
struct AnyDeclContent
{
    using Parent = AnyValue;
    static bool contains(const Value* value) { return isValueOfClass(value, ValueClass::Path); }
};

// clang-format off
//
// For each content class, the category of the paths that reach a content of the class.
// The category of an abstract class holds the paths of the classes that it contains.
//
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
% for _, class in ipairs(schema.classes) do
%   local parent = class.parent and (class.parent.name .. "DeclContent") or "AnyDeclContent"

struct $(class.name)DeclContent
{
    using Parent = $(parent);
    static constexpr DeclContentClass contentClass = DeclContentClass::$(class.name);
    static bool contains(const Value* value) { return isPathToContentOfClass(value, contentClass); }
};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h.fiddle"
#endif // FIDDLE END
// clang-format on

/// A reference to a path that reaches a content of the class that the category `D`
/// names, or a null reference.
///
/// `getBindingOfPath`, `getContentOfPath` and `getBaseOfPath` read the parts of the path,
/// as they do for any path.
///
template<typename D>
using DeclRef = ValueRef<D>;

} // namespace SlangRemastered
