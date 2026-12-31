// slang-remastered-decls.cpp
#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

//
// This file holds the tables behind `getDeclContentClassInfo` and `findRateInfo`. Text
// templates generate both from the schema `slang-remastered-decl-defs.lua`, so that a
// class or a rate that a change adds to the schema has its entry without a change to
// this file. `../front-end.md` describes text templates.
//

namespace SlangRemastered
{

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
%
% -- The C++ expression for a description of a class, which is null when the class has
% -- none.
% local function getStringOrNull(text)
%     return text and ('"' .. text .. '"') or "nullptr"
% end
%
% -- The C++ expression for the content class with the name `className`, which is
% -- `Count` when a rate gives a keyword no class.
% local function getClassOrCount(className)
%     return "DeclContentClass::" .. (className or "Count")
% end
%
% -- The initializer of the `RateInfo` of `rate`, which has no name when `rate` is the
% -- record of the declarations without a rate modifier.
% local function getRateInitializer(rate)
%     return "{" .. getStringOrNull(rate.name) .. ", "
%         .. getClassOrCount(rate.classOfLet) .. ", "
%         .. getClassOrCount(rate.classOfVar) .. ", "
%         .. getClassOrCount(rate.classOfParam) .. ", "
%         .. (rate.isRateOfEntryPointParameter and "true" or "false") .. "}"
% end

/// The `DeclContentClassInfo` of each class, at the index that is the value of the class.
///
const DeclContentClassInfo kContentClassInfos[] = {
% for _, class in ipairs(schema.classes) do
    {
        "$(class.name)",
        $(getStringOrNull(class.description)),
        $(getStringOrNull(class.descriptionAsContainer)),
        $(class.isAbstract and "true" or "false"),
        $(class.containedClassCount),
        $(class.hasParameterScope and "true" or "false"),
        $(class.hasMemberScope and "true" or "false"),
        $(class.isOverloadable and "true" or "false"),
        $(class.denotesType and "true" or "false"),
    },
% end
};

/// The `RateInfo` of each rate, in the order of the schema.
///
const RateInfo kRateInfos[] = {
% for _, rate in ipairs(schema.rates) do
    $(getRateInitializer(rate)),
% end
};

/// The `RateInfo` of the declarations that have no rate modifier.
///
const RateInfo kInfoOfDeclarationsWithoutRate = $(getRateInitializer(schema.withoutRate));
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-decls.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(SLANG_COUNT_OF(kContentClassInfos) == size_t(DeclContentClass::Count));

} // namespace

const DeclContentClassInfo& getDeclContentClassInfo(DeclContentClass contentClass)
{
    SLANG_ASSERT(contentClass < DeclContentClass::Count);
    return kContentClassInfos[Index(contentClass)];
}

bool isSameOrContainedClass(DeclContentClass contentClass, DeclContentClass outerClass)
{
    // A class and the classes that it contains have consecutive values, which begin
    // with the value of the class.
    //
    const Index firstClass = Index(outerClass);
    const Index lastClass = firstClass + getDeclContentClassInfo(outerClass).containedClassCount;
    return Index(contentClass) >= firstClass && Index(contentClass) <= lastClass;
}

const RateInfo* findRateInfo(UnownedStringSlice name)
{
    for (const RateInfo& rateInfo : kRateInfos)
    {
        if (name == UnownedStringSlice(rateInfo.name))
            return &rateInfo;
    }
    return nullptr;
}

const RateInfo& getInfoOfDeclarationsWithoutRate()
{
    return kInfoOfDeclarationsWithoutRate;
}

ConstArrayView<const DeclBinding*> findBindingsWithName(const Scope& scope, UnownedStringSlice name)
{
    // The bindings are in the order of their names, so the bindings with one name are
    // consecutive. A binary search finds the first binding whose name is not less than
    // `name`, and the bindings with the name run from there.
    //
    const ConstArrayView<const DeclBinding*> bindings = scope.bindingsByName;
    Index first = 0;
    Index end = bindings.getCount();
    while (first < end)
    {
        const Index middle = first + (end - first) / 2;
        if (compare(bindings[middle]->name, name) < 0)
            first = middle + 1;
        else
            end = middle;
    }
    Index count = 0;
    while (first + count < bindings.getCount() && bindings[first + count]->name == name)
        count++;
    return makeConstArrayView(bindings.getBuffer() + first, count);
}

const DeclContent* getLeafContent(const DeclBinding* binding)
{
    // A declaration has at most one generic parameters clause, so a generic content
    // wraps a content of another class.
    //
    const DeclContent* content = binding->content;
    if (content->contentClass != DeclContentClass::Generic)
        return content;
    SLANG_ASSERT(content->innerContent->contentClass != DeclContentClass::Generic);
    return content->innerContent;
}

bool isOverloadable(const DeclBinding* binding)
{
    return getDeclContentClassInfo(getLeafContent(binding)->contentClass).isOverloadable;
}

} // namespace SlangRemastered
