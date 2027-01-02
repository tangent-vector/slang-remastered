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
/// Code that goes on to use a value as one of a category takes the reference from
/// `as<C>` and passes that reference on. Code that only asks the question, and does
/// nothing with the value that depends on the answer, calls `C::contains`.
///
/// The functions of `slang-remastered-values.h`, which this file builds on, cannot name
/// a typed reference: each takes and returns a `const Value*`, and asserts the category
/// that it requires.
///
/// Beside `AnyValue`, there are three sorts of category:
///
/// - A *category of a value class* holds the values of one value class, and of the
///   classes that the class contains. Its name is the name of the value class:
///   `TupleType` holds the tuple types, and `Path` holds every path. The error value
///   belongs to the category `ErrorValue` alone.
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
/// A category by classifier and a category of paths can hold the same paths, as
/// `Interface` and `InterfaceDeclContent` do, and they differ in the error value. A
/// function that takes the result of a check requires the category by classifier, so
/// that the error value of a reported mistake passes through it. A function that reads
/// the declaration which a path reaches requires the category of paths.
///
/// A membership test reads the value alone. The classifier of a path to a variable or
/// to a function follows from facts that an analysis computes, so no category here is
/// about such a classifier. `slang-remastered-values.cpp` defines each membership test
/// that this file only declares.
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
/// The class derives from the reference of `C::Parent`. The conversion of a reference
/// to the reference of an ancestor category is therefore the conversion of a derived
/// class to its base, and the constructors of the chain assert, one after the other,
/// that the value belongs to `C` and to each ancestor of `C`.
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
    SLANG_ASSERT(value);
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
// ## Categories of Value Classes
//

// clang-format off
//
// For each value class, the category of the values of the class. The category of an
// abstract class holds the values of the classes that it contains. The accessors of
// `slang-remastered-values.h`, such as `getElementsOfTupleType`, read the parts of a
// value of one class.
//
#if 0 // FIDDLE TEMPLATE:
% local valueSchema = require("source/slang-remastered/front-end/hir/slang-remastered-value-defs.lua")
% for _, class in ipairs(valueSchema.classes) do
%   local parent = class.parent and class.parent.name or "AnyValue"

struct $(class.name)
{
    using Parent = $(parent);
    static constexpr ValueClass valueClass = ValueClass::$(class.name);
    static bool contains(const Value* value) { return isValueOfClass(value, valueClass); }
};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h.fiddle"
#endif // FIDDLE END
// clang-format on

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
/// content, and is no interface. The category of paths `InterfaceDeclContent` holds the
/// same paths, and not the error value.
///
struct Interface
{
    using Parent = AnyValue;
    static bool contains(const Value* value);
};

/// The *kinds*: the values of the level 2, which classify types, interfaces and
/// propositions, and the error value. The classifier of a generic declaration that
/// declares a type or an interface is a kind as well.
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

// clang-format off
//
// For each content class, the category of the paths that reach a content of the class.
// The category of an abstract class holds the paths of the classes that it contains,
// and the category `Path`, of every path, is the parent of the categories of the
// classes that no class contains.
//
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
% for _, class in ipairs(schema.classes) do
%   local parent = class.parent and (class.parent.name .. "DeclContent") or "Path"

struct $(class.name)DeclContent
{
    using Parent = $(parent);
    static constexpr DeclContentClass contentClass = DeclContentClass::$(class.name);
    static bool contains(const Value* value) { return isPathToContentOfClass(value, contentClass); }
};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h.fiddle"
#endif // FIDDLE END
// clang-format on

/// A reference to a path that reaches a content of the class that the category `D`
/// names, or a null reference.
///
/// `D` must be the category of paths of a content class. The second template parameter
/// exists to enforce that: only such a category declares `contentClass`, so the alias
/// does not compile for any other category.
///
/// `getBindingOfPath`, `getContentOfPath` and `getBaseOfPath` read the parts of the path,
/// as they do for any path.
///
template<typename D, DeclContentClass = D::contentClass>
using DeclRef = ValueRef<D>;

} // namespace SlangRemastered
