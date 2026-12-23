// unit-test-hir-node-classes.cpp

//
// This file tests that the build generates the node classes of a second node schema
// beside those of the concrete syntax tree, and that a source file can use the classes
// of both. `unit-test-node-classes.cpp` tests what the generated code of a schema does.
//
// The second schema is that of the high-level intermediate representation,
// `hir-node-defs.lua` in `../front-end/schema/`, whose classes form this tree, with the
// tag of each concrete class:
//
//     Node
//         PlaceholderValue
//             PlaceholderConstant    0
//             PlaceholderSum         1
//         PlaceholderUse             2
//

#include "slang-remastered/front-end/schema/slang-remastered-cst-nodes.h"
#include "slang-remastered/front-end/schema/slang-remastered-hir-nodes.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>

using namespace SlangRemastered;

// Each schema numbers its concrete classes from 0, and the tag range of a class holds
// tags of its own schema.
//
static_assert(uint32_t(HIRPlaceholderConstant::kTag) == 0);
static_assert(uint32_t(HIRPlaceholderUse::kTag) == 2);
static_assert(HIRPlaceholderValue::kTagRange.contains(HIRNodeTag::PlaceholderSum));
static_assert(!HIRPlaceholderValue::kTagRange.contains(HIRNodeTag::PlaceholderUse));

SLANG_UNIT_TEST(nodeClassesOfTwoSchemas, NoRenderApi)
{
    HIRPlaceholderConstant constant;
    HIRPlaceholderUse use;
    use.value = &constant;
    CSTPlaceholderLeaf leaf;

    // The functions over a node have the same names for both schemas, and the type of
    // the node selects the function of its schema.
    //
    HIRNode* hirNode = &use;
    CSTNode* cstNode = &leaf;
    SLANG_CHECK(as<HIRPlaceholderUse>(hirNode) == &use);
    SLANG_CHECK(as<HIRPlaceholderValue>(hirNode) == nullptr);
    SLANG_CHECK(as<CSTPlaceholderLeaf>(cstNode) == &leaf);

    int childCount = 0;
    forEachChild(hirNode, [&](HIRNode* child) {
        SLANG_CHECK(child == &constant);
        childCount++;
    });
    SLANG_CHECK(childCount == 1);

    SLANG_CHECK(strcmp(getNodeClassInfo(HIRNodeTag::PlaceholderUse).name, "PlaceholderUse") == 0);
    SLANG_CHECK(strcmp(getNodeClassInfo(CSTNodeTag::PlaceholderLeaf).name, "PlaceholderLeaf") == 0);
}
