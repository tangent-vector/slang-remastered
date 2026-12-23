// slang-remastered-node-classes.h
#pragma once

///
/// This file declares the types that the C++ code of every node schema uses, which the
/// build generates from the templates in `node-templates.lua`.
///
/// `schema.md` defines the terms that the declarations use: node schema, node class, tag,
/// tag range, and field.
///

#include "core/slang-array-view.h"
#include "core/slang-common.h"

#include <stdint.h>

namespace SlangRemastered
{

/// The tag range of a node class, in a schema whose tags have the type `Tag`.
///
template<typename Tag>
struct NodeTagRange
{
    /// The lowest tag of the range.
    ///
    Tag firstTag;

    /// The number of tags in the range.
    ///
    uint16_t tagCount;

    /// Is `tag` one of the tags of this range?
    ///
    constexpr bool contains(Tag tag) const
    {
        // We subtract as unsigned numbers, so that a tag below `firstTag` gives a
        // difference above every count, and one comparison decides both bounds.
        //
        return uint32_t(tag) - uint32_t(firstTag) < uint32_t(tagCount);
    }
};

/// The kind of a field of a node class.
///
enum class NodeFieldKind : uint8_t
{
    /// The field refers to one node.
    Child,

    /// The field refers to a sequence of nodes.
    ChildList,

    /// The field holds a value that is not a node.
    Value,
};

/// What a node schema says about one field of a node class.
///
struct NodeFieldInfo
{
    /// The name of the field.
    ///
    const char* name;

    /// The kind of the field.
    ///
    NodeFieldKind kind;

    /// The index, in the class table of the schema, of the class of the nodes that the
    /// field refers to, or -1 for a field of the kind `Value`.
    ///
    int childClassIndex;
};

/// What a node schema says about one node class.
///
/// The _class table_ of a schema is the array that holds a `NodeClassInfo` for each class
/// of the schema, in depth-first order, so that a class comes before the classes that
/// derive from it.
///
struct NodeClassInfo
{
    /// The name of the class in the schema, without the prefix of the schema.
    ///
    const char* name;

    /// The description of a concrete class, or null for an abstract class.
    ///
    const char* description;

    /// The index of the parent of the class in the class table, or -1 for the root.
    ///
    int parentIndex;

    /// The fields that the class adds to those of its parent.
    ///
    Slang::ConstArrayView<NodeFieldInfo> fields;

    /// The lowest tag of the tag range of the class, as a number.
    ///
    uint16_t firstTag;

    /// The number of tags in the tag range of the class.
    ///
    uint16_t tagCount;

    /// Is the class abstract?
    ///
    bool isAbstract;
};

} // namespace SlangRemastered
