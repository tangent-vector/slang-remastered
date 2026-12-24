// slang-remastered-cst-classes.cpp
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"

//
// This file holds the tables behind `getCSTClassInfo`, and implements `visitFields`.
// Text templates generate both from the schema `slang-remastered-cst-defs.lua`, so that
// a class that a change adds to the schema has its entries without a change to this file.
// `../front-end.md` describes text templates.
//
// The tables are constants in three layers, each of which the next refers to:
//
// - For each field that holds tokens, the sets of lexeme kinds that the field accepts,
//   and for a field that holds a keyword, the spellings of the keyword
// - For each class, the `CSTFieldInfo` of each of its fields
// - The `CSTClassInfo` of each class, at the index that is the value of the class
//

namespace SlangRemastered
{

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")
%
% -- The name of a constant of this file that belongs to a field. A class has the fields
% -- of its parent as well as its own, and each constant of the first layer is written
% -- once, for the class that declares the field.
% local function getFieldConstantName(field, suffix)
%     return "k" .. field.declaringClass .. field.name:sub(1, 1):upper() .. field.name:sub(2) .. suffix
% end
%
% -- The first layer.
% for _, class in ipairs(schema.classes) do
%     for _, field in ipairs(class.fields) do
%         if field.tokens then
const LexemeKindRange $(getFieldConstantName(field, "TokenKinds"))[] = {
%             for _, tokenSet in ipairs(field.tokens) do
%                 if tokenSet.isClass then
    LexemeClasses::k$(tokenSet.name),
%                 else
    LexemeKindRange(LexemeKind::$(tokenSet.name), 1),
%                 end
%             end
};
%         end
%         if field.keywords then
const char* const $(getFieldConstantName(field, "Keywords"))[] = {
%             for _, spelling in ipairs(field.keywords) do
    "$(spelling)",
%             end
};
%         end
%     end
% end
%
% -- The second layer. A class with no field has no table, because an array of C++ has
% -- at least one element.
% for _, class in ipairs(schema.classes) do
%     if #class.allFields > 0 then

const CSTFieldInfo k$(class.name)Fields[] = {
%         for _, field in ipairs(class.allFields) do
    {
        "$(field.name)",
        CSTFieldKind::$(field.kind),
        $(field.isOptional and "true" or "false"),
        $(field.hasOneSpelling and "true" or "false"),
        $(field.isNonEmpty and "true" or "false"),
        CSTNodeClass::$(field.class or "Count"),
        LexemeKind::$(field.separator or "Count"),
%             if field.tokens then
        $(getFieldConstantName(field, "TokenKinds")),
        SLANG_COUNT_OF($(getFieldConstantName(field, "TokenKinds"))),
%             else
        nullptr,
        0,
%             end
%             if field.keywords then
        $(getFieldConstantName(field, "Keywords")),
        SLANG_COUNT_OF($(getFieldConstantName(field, "Keywords"))),
%             else
        nullptr,
        0,
%             end
    },
%         end
};
%     end
% end

// The third layer.
const CSTClassInfo kClassInfos[] = {
% for _, class in ipairs(schema.classes) do
    {
        "$(class.name)",
%     if class.description then
        "$(class.description)",
%     else
        nullptr,
%     end
        $(class.isAbstract and "true" or "false"),
        $(class.containedClassCount),
%     if #class.allFields > 0 then
        k$(class.name)Fields,
        SLANG_COUNT_OF(k$(class.name)Fields),
%     else
        nullptr,
        0,
%     end
%     -- The schema counts the fields of a class from one, and C++ counts them from zero.
%     if class.alternativeFields then
        $(class.alternativeFields.first - 1),
        $(class.alternativeFields.second - 1),
%     else
        -1,
        -1,
%     end
    },
% end
};
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(
    SLANG_COUNT_OF(kClassInfos) == size_t(CSTNodeClass::Count),
    "the table needs one entry for each node class");

} // namespace

bool CSTFieldInfo::canHoldTokenOfKind(LexemeKind lexemeKind) const
{
    for (const LexemeKindRange& tokenKindSet : getTokenKinds())
    {
        if (tokenKindSet.contains(lexemeKind))
            return true;
    }
    return false;
}

const CSTClassInfo& getCSTClassInfo(CSTNodeClass nodeClass)
{
    SLANG_RELEASE_ASSERT(uint16_t(nodeClass) < uint16_t(CSTNodeClass::Count));
    return kClassInfos[uint16_t(nodeClass)];
}

bool isSameOrContainedClass(CSTNodeClass nodeClass, CSTNodeClass outerClass)
{
    return isClassInRangeOfClass(
        nodeClass,
        outerClass,
        getCSTClassInfo(outerClass).containedClassCount);
}

//
// # Visiting the Fields of a Node
//
// The fields of a node are members of the struct of its class, so `visitFields` has to
// convert the node to that struct before it can read them. The text template below
// writes one function for each concrete class that has a field, which passes each
// member of a node of that class to the function of the visitor for the kind of its
// field. The template writes the members in the order of the fields of the class, which
// is the order of the `CSTFieldInfo` table of the class.
//
// A walk of a tree calls `visitFields` once for each level of the tree that it is in,
// so the stack frame of `visitFields` bounds the depth of the trees that a walk can
// cover. The function for a class is therefore a function of its own, and not a case
// of one `switch` in `visitFields`: a C++ compiler that does not optimize gives the
// frame of a function room for the temporary values of every one of its cases at once.
//

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")
% local visitFunctionNames = {
%     Token = "visitToken",
%     Child = "visitChild",
%     List = "visitList",
%     SeparatedList = "visitSeparatedList",
%     SeparatedTokens = "visitSeparatedTokens",
% }
% for _, class in ipairs(schema.classes) do
%     if not class.isAbstract and #class.allFields > 0 then
void visitFieldsOf$(class.name)(const CST$(class.name)* node, const CSTFieldInfo* fields, CSTFieldVisitor& visitor)
{
%         for fieldIndex, field in ipairs(class.allFields) do
%             local needsConversion = field.kind == "List" or field.kind == "SeparatedList"
    visitor.$(visitFunctionNames[field.kind])(fields[$(fieldIndex - 1)], node->$(field.name)$(needsConversion and ".asNodes()" or ""));
%         end
}

%     end
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

} // namespace

void visitFields(const CSTNode* node, CSTFieldVisitor& visitor)
{
    // We call the function for the class of the node, with the node as the struct of
    // that class. A class without a field has no function, and a node of it has nothing
    // to visit.
    //
    const CSTFieldInfo* fields = getCSTClassInfo(node->nodeClass).fields;
    switch (node->nodeClass)
    {
        // clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")
% for _, class in ipairs(schema.classes) do
%     if not class.isAbstract then
    case CSTNodeClass::$(class.name):
%         if #class.allFields > 0 then
        visitFieldsOf$(class.name)(static_cast<const CST$(class.name)*>(node), fields, visitor);
%         end
        return;
%     end
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 2
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.cpp.fiddle"
#endif // FIDDLE END
       // clang-format on

    // No node has an abstract class as its class.
    //
    default:
        SLANG_RELEASE_ASSERT(!"a node has an abstract class as its class");
        return;
    }
}

} // namespace SlangRemastered
