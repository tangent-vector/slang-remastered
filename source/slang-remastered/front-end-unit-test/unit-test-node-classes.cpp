// unit-test-node-classes.cpp

//
// This file tests the C++ code that the build generates for the node classes of a node
// schema, from the templates in `../front-end/schema/node-templates.lua`. The subject is
// the code for the schema of the concrete syntax tree, `cst-node-defs.lua` in the same
// directory, whose classes form this tree, with the tag of each concrete class:
//
//     Node
//         PlaceholderLeaf        0
//         PlaceholderGroup
//             PlaceholderPair    1
//             PlaceholderList    2
//

#include "slang-remastered/front-end/schema/slang-remastered-cst-nodes.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>
#include <type_traits>

using namespace SlangRemastered;

namespace
{

//
// # The Tags and the Tag Ranges
//
// The tags and the tag ranges are constants, so the compiler checks them, and this part
// of the file holds no unit test.
//

static_assert(uint32_t(CSTPlaceholderLeaf::kTag) == 0);
static_assert(uint32_t(CSTPlaceholderPair::kTag) == 1);
static_assert(uint32_t(CSTPlaceholderList::kTag) == 2);
static_assert(uint32_t(CSTNodeTag::Count) == 3);

/// Does the tag range of `Class` hold the tag of each class of `ConcreteClasses` that is
/// `Class` or derives from it, and the tag of no other class of `ConcreteClasses`?
///
template<typename Class, typename... ConcreteClasses>
constexpr bool doesTagRangeHoldExactlyTheDerivedClasses()
{
    return (
        (Class::kTagRange.contains(ConcreteClasses::kTag) ==
         std::is_base_of_v<Class, ConcreteClasses>) &&
        ...);
}

/// Does the tag range of `Class` hold exactly the tags of the concrete classes of the
/// schema that are `Class` or derive from it?
///
template<typename Class>
constexpr bool isTagRangeCorrect = doesTagRangeHoldExactlyTheDerivedClasses<
    Class,
    CSTPlaceholderLeaf,
    CSTPlaceholderPair,
    CSTPlaceholderList>();

static_assert(isTagRangeCorrect<CSTNode>);
static_assert(isTagRangeCorrect<CSTPlaceholderLeaf>);
static_assert(isTagRangeCorrect<CSTPlaceholderGroup>);
static_assert(isTagRangeCorrect<CSTPlaceholderPair>);
static_assert(isTagRangeCorrect<CSTPlaceholderList>);

/// A visitor that returns a number that identifies the concrete class of the node that
/// it visits.
///
struct ClassNumberVisitor
{
    int visit(const CSTPlaceholderLeaf*) { return 10; }
    int visit(const CSTPlaceholderPair*) { return 20; }
    int visit(const CSTPlaceholderList*) { return 30; }
};

} // namespace

SLANG_UNIT_TEST(nodeClassCast, NoRenderApi)
{
    CSTPlaceholderPair pair;
    CSTNode* node = &pair;

    // A node is a node of its concrete class and of each class that the concrete class
    // derives from, and of no other class.
    //
    SLANG_CHECK(node->tag == CSTNodeTag::PlaceholderPair);
    SLANG_CHECK(as<CSTPlaceholderPair>(node) == &pair);
    SLANG_CHECK(as<CSTPlaceholderGroup>(node) == &pair);
    SLANG_CHECK(as<CSTNode>(node) == &pair);
    SLANG_CHECK(as<CSTPlaceholderLeaf>(node) == nullptr);
    SLANG_CHECK(as<CSTPlaceholderList>(node) == nullptr);

    // The cast accepts a null pointer, and a pointer to a `const` node.
    //
    CSTNode* nullNode = nullptr;
    const CSTNode* constNode = &pair;
    SLANG_CHECK(as<CSTPlaceholderPair>(nullNode) == nullptr);
    SLANG_CHECK(as<CSTPlaceholderGroup>(constNode) == &pair);
}

SLANG_UNIT_TEST(nodeClassVisitorDispatch, NoRenderApi)
{
    CSTPlaceholderLeaf leaf;
    CSTPlaceholderPair pair;
    CSTPlaceholderList list;
    const CSTNode* nodes[] = {&leaf, &pair, &list};

    // The dispatch calls the overload for the concrete class of each node, although the
    // static type of each pointer is the root class.
    //
    ClassNumberVisitor visitor;
    SLANG_CHECK(dispatchByConcreteClass(nodes[0], visitor) == 10);
    SLANG_CHECK(dispatchByConcreteClass(nodes[1], visitor) == 20);
    SLANG_CHECK(dispatchByConcreteClass(nodes[2], visitor) == 30);
}

SLANG_UNIT_TEST(nodeClassChildEnumeration, NoRenderApi)
{
    // We build a list whose elements are a leaf, a null pointer, and a pair, and a pair
    // whose first child is the list and whose second child is null.
    //
    CSTPlaceholderLeaf leaf;
    CSTPlaceholderPair innerPair;
    CSTNode* elements[] = {&leaf, nullptr, &innerPair};
    CSTPlaceholderList list;
    list.elements = Slang::makeConstArrayView(elements);
    CSTPlaceholderPair outerPair;
    outerPair.first = &list;

    // The enumeration gives the children of a node in the order of the fields, and
    // passes over each null pointer.
    //
    const CSTNode* children[4] = {};
    int childCount = 0;
    auto recordChild = [&](const CSTNode* child) { children[childCount++] = child; };

    forEachChild(&list, recordChild);
    SLANG_CHECK(childCount == 2);
    SLANG_CHECK(children[0] == &leaf);
    SLANG_CHECK(children[1] == &innerPair);

    childCount = 0;
    forEachChild(&outerPair, recordChild);
    SLANG_CHECK(childCount == 1);
    SLANG_CHECK(children[0] == &list);

    // A class without a field that refers to a node has no child.
    //
    childCount = 0;
    forEachChild(&leaf, recordChild);
    SLANG_CHECK(childCount == 0);
}

SLANG_UNIT_TEST(nodeClassTable, NoRenderApi)
{
    // The class table lists the classes in depth-first order, so the root is first and
    // `PlaceholderPair` is fourth.
    //
    const NodeClassInfo& rootInfo = kCSTNodeClassInfos[0];
    SLANG_CHECK(strcmp(rootInfo.name, "Node") == 0);
    SLANG_CHECK(rootInfo.description == nullptr);
    SLANG_CHECK(rootInfo.parentIndex == -1);
    SLANG_CHECK(rootInfo.isAbstract);
    SLANG_CHECK(rootInfo.firstTag == 0);
    SLANG_CHECK(rootInfo.tagCount == 3);

    // The function finds the entry of a concrete class by the tag of the class.
    //
    const NodeClassInfo& pairInfo = getNodeClassInfo(CSTNodeTag::PlaceholderPair);
    SLANG_CHECK(&pairInfo == &kCSTNodeClassInfos[3]);
    SLANG_CHECK(strcmp(pairInfo.name, "PlaceholderPair") == 0);
    SLANG_CHECK(strcmp(pairInfo.description, "placeholder pair") == 0);
    SLANG_CHECK(!pairInfo.isAbstract);
    SLANG_CHECK(pairInfo.firstTag == 1);
    SLANG_CHECK(pairInfo.tagCount == 1);

    // The parent of `PlaceholderPair` is `PlaceholderGroup`, the third class.
    //
    SLANG_CHECK(pairInfo.parentIndex == 2);
    SLANG_CHECK(strcmp(kCSTNodeClassInfos[2].name, "PlaceholderGroup") == 0);

    // An entry holds the fields that its class adds, and not those of an ancestor:
    // `label` is a field of `PlaceholderGroup`.
    //
    SLANG_CHECK(pairInfo.fields.getCount() == 2);
    const NodeFieldInfo& secondInfo = pairInfo.fields[1];
    SLANG_CHECK(strcmp(secondInfo.name, "second") == 0);
    SLANG_CHECK(secondInfo.kind == NodeFieldKind::Child);
    SLANG_CHECK(secondInfo.childClassIndex == 1);

    const NodeFieldInfo& labelInfo = kCSTNodeClassInfos[2].fields[0];
    SLANG_CHECK(strcmp(labelInfo.name, "label") == 0);
    SLANG_CHECK(labelInfo.kind == NodeFieldKind::Value);
    SLANG_CHECK(labelInfo.childClassIndex == -1);

    const NodeClassInfo& listInfo = getNodeClassInfo(CSTNodeTag::PlaceholderList);
    SLANG_CHECK(listInfo.fields[0].kind == NodeFieldKind::ChildList);
    SLANG_CHECK(listInfo.fields[0].childClassIndex == 0);
}
