-- node-templates.lua

--
-- This file holds the templates from which the build generates the C++ code for the
-- node classes of a node schema, and fills them in for a schema that `node-schema.lua`
-- has read. `schema.md` defines the terms that this file uses.
--
-- A header generates the code for one schema with a text template of this form, inside
-- the namespace `SlangRemastered`:
--
--     % local schema = require("source/slang-remastered/front-end/schema/cst-node-defs.lua")
--     % local nodeTemplates = require("source/slang-remastered/front-end/schema/node-templates.lua")
--     $(nodeTemplates.getNodeClassesCode(schema))
--
-- The header includes `slang-remastered-node-classes.h` before the template, because the
-- generated code uses the types that it declares.
--
-- The templates are in this file, and not in the text template of a header, because the
-- front end has more than one node schema, and the tool evaluates a text template for
-- the one file that holds it. Each template below is a Lua string that holds C++ text
-- with placeholders, and the function `fill` puts values in their place.
--

local M = {}

--
-- # Filling In a Template
--

-- Get the text of `template` with a value in the place of each placeholder.
--
-- A placeholder has the form `$(key)`, and `values` gives the value for each key.
--
local function fill(template, values)
    local text = template:gsub("%$%(([%a_][%w_]*)%)", function(key)
        local value = values[key]
        assert(value ~= nil, "a node template has no value for `" .. key .. "`")
        return tostring(value)
    end)
    return text
end

-- Get the text that `fill` produces from `template` for each item of `list`, joined.
--
-- `getValues` is a function that returns the values for one item.
--
local function fillForEach(template, list, getValues)
    local texts = {}
    for _, item in ipairs(list) do
        table.insert(texts, fill(template, getValues(item)))
    end
    return table.concat(texts)
end

-- Get the C++ string literal for `text`.
--
local function getStringLiteral(text)
    return '"' .. text:gsub('[\\"]', "\\%0") .. '"'
end

--
-- # The Names of the Generated Declarations
--

-- Get the values that every template takes for `schema`: the names of the declarations
-- that the generated code has once for the schema.
--
local function getSchemaValues(schema)
    return {
        prefix = schema.prefix,
        root = schema.prefix .. schema.root.name,
        tagType = schema.prefix .. "NodeTag",
        rangeType = schema.prefix .. "NodeTagRange",
        classTable = "k" .. schema.prefix .. "NodeClassInfos",
    }
end

-- Get the values that a template takes for the class `class` of `schema`: the values
-- for the schema, and the names that belong to the class.
--
local function getClassValues(schema, class)
    local values = getSchemaValues(schema)
    values.name = class.name
    values.class = schema.prefix .. class.name
    values.firstTagName = class.firstConcreteClass.name
    values.tagCount = class.tagCount
    return values
end

--
-- # The Tags
--

local TAG_ENUMERATION = [[
/// The tag of a concrete class among the node classes of `$(root)`.
///
enum class $(tagType) : uint16_t
{
$(enumerators)
    /// The number of concrete classes, which is not the tag of a class.
    Count,
};

/// The tag range of a node class of `$(root)`.
///
using $(rangeType) = NodeTagRange<$(tagType)>;

]]

local function getTagEnumeration(schema)
    local values = getSchemaValues(schema)
    values.enumerators = fillForEach("    $(name),\n", schema.concreteClasses, function(class)
        return { name = class.name }
    end)
    return fill(TAG_ENUMERATION, values)
end

--
-- # The Classes
--
-- The generated code declares every class before it defines any, so that a field of a
-- class can refer to a class that the schema defines later in depth-first order.
--

local FORWARD_DECLARATION = "struct $(class);\n"

-- The definition of a class is assembled from the parts below, because a class is the
-- root or has a parent, and is abstract or concrete, in any combination.

local CLASS_DEFINITION = [[

/// $(summary)
///
struct $(class)$(base)
{
$(tagConstants)$(tagMember)$(members)
$(constructor)};
]]

local CONCRETE_TAG_CONSTANTS = [[
    /// The tag of this class.
    ///
    static constexpr $(tagType) kTag = $(tagType)::$(name);

    /// The tag range of this class, which holds its own tag only.
    ///
    static constexpr $(rangeType) kTagRange{kTag, 1};
]]

local ABSTRACT_TAG_CONSTANTS = [[
    /// The tag range of this class.
    ///
    static constexpr $(rangeType) kTagRange{$(tagType)::$(firstTagName), $(tagCount)};
]]

local TAG_MEMBER = [[

    /// The tag of the concrete class of this node.
    ///
    $(tagType) tag;
]]

-- A node of a concrete class is created with its tag. An abstract class has no public
-- constructor, so that a program cannot create a node that has no concrete class.

local CONCRETE_CONSTRUCTOR = [[
    $(class)()
        : $(tagInitializer)(kTag)
    {
    }
]]

local ABSTRACT_CONSTRUCTOR = [[
protected:
    explicit $(class)($(tagType) tag)
        : $(tagInitializer)(tag)
    {
    }
]]

-- The declaration of the member for a field, by the kind of the field.
local MEMBER_BY_KIND = {
    Child = "\n    $(childClass)* $(name) = nullptr;\n",
    ChildList = "\n    Slang::ConstArrayView<$(childClass)*> $(name);\n",
    Value = "\n    $(cppType) $(name) = {};\n",
}

-- Get the values that a template takes for the field `field` of a class of `schema`.
--
local function getFieldValues(schema, field)
    local values = { name = field.name, kind = field.kind, cppType = field.cppType }
    if field.childClass then
        values.childClass = schema.prefix .. field.childClass.name
    end
    return values
end

local function getClassDefinition(schema, class)
    local values = getClassValues(schema, class)

    -- The root holds the tag of a node, and every other class passes the tag to the
    -- constructor of its parent.
    if class.parent then
        values.base = " : " .. schema.prefix .. class.parent.name
        values.tagMember = ""
        values.tagInitializer = schema.prefix .. class.parent.name
    else
        values.base = ""
        values.tagMember = fill(TAG_MEMBER, values)
        values.tagInitializer = "tag"
    end

    if class.isAbstract then
        values.summary = "A node of a class that derives from `" .. class.name .. "`."
        values.tagConstants = fill(ABSTRACT_TAG_CONSTANTS, values)
        values.constructor = fill(ABSTRACT_CONSTRUCTOR, values)
    else
        values.summary = "A node of the class `" .. class.name .. "`: " .. class.description .. "."
        values.tagConstants = fill(CONCRETE_TAG_CONSTANTS, values)
        values.constructor = fill(CONCRETE_CONSTRUCTOR, values)
    end

    local members = {}
    for _, field in ipairs(class.fields) do
        table.insert(members, fill(MEMBER_BY_KIND[field.kind], getFieldValues(schema, field)))
    end
    values.members = table.concat(members)

    return fill(CLASS_DEFINITION, values)
end

local function getClasses(schema)
    local function getValues(class)
        return getClassValues(schema, class)
    end

    local texts = { fillForEach(FORWARD_DECLARATION, schema.classes, getValues) }
    for _, class in ipairs(schema.classes) do
        table.insert(texts, getClassDefinition(schema, class))
    end
    return table.concat(texts)
end

--
-- # The Functions Over a Node
--
-- Each function below is generated twice, for a pointer to a node and for a pointer to
-- a `const` node. The placeholder `$(const)` stands for `const ` or for nothing.
--

local CAST_FUNCTION = [[

/// Get `node` as a node of the class `T`.
///
/// Returns null when `node` is null, and when the class of `node` is neither `T` nor a
/// class that derives from `T`.
///
template<typename T>
$(const)T* as($(const)$(root)* node)
{
    if (!node)
        return nullptr;
    if (!T::kTagRange.contains(node->tag))
        return nullptr;
    return static_cast<$(const)T*>(node);
}
]]

local VISITOR_DISPATCH = [[

/// Call `visitor.visit` with `node` as a pointer to its concrete class.
///
/// Returns what the call returns. `Visitor` has an overload of `visit` for a pointer to
/// each concrete class of `$(root)`, and the overloads have one result type.
///
template<typename Visitor>
decltype(auto) dispatchByConcreteClass($(const)$(root)* node, Visitor&& visitor)
{
    switch (node->tag)
    {
$(cases)    case $(tagType)::Count:
        break;
    }
    SLANG_UNREACHABLE("a node whose tag is not the tag of a concrete class");
}
]]

local VISITOR_DISPATCH_CASE = [[
    case $(tagType)::$(name):
        return visitor.visit(static_cast<$(const)$(class)*>(node));
]]

local CHILD_ENUMERATION = [[

/// Call `callback` with a pointer to each child of `node`.
///
/// The children of a node are the nodes that its fields of the kinds `Child` and
/// `ChildList` refer to. The function takes the fields in the order in which the schema
/// lists them, with the fields of an ancestor before those of the class, and passes
/// over a field or an element of a list that is null.
///
template<typename Callback>
void forEachChild($(const)$(root)* node, Callback&& callback)
{
    switch (node->tag)
    {
$(cases)    case $(tagType)::Count:
        break;
    }
    SLANG_UNREACHABLE("a node whose tag is not the tag of a concrete class");
}
]]

local CHILD_ENUMERATION_CASE = [[
    case $(tagType)::$(name):
    {
        auto concreteNode = static_cast<$(const)$(class)*>(node);
$(visits)        return;
    }
]]

-- The case for a class that has no child field declares no variable, because the
-- compiler would report a variable that nothing uses.
local CHILD_ENUMERATION_CASE_WITHOUT_CHILDREN = [[
    case $(tagType)::$(name):
        return;
]]

-- The statements that call the callback for a field, by the kind of the field. A field
-- of the kind `Value` has no child.
local CHILD_VISIT_BY_KIND = {
    Child = [[
        if (concreteNode->$(name))
            callback(concreteNode->$(name));
]],
    ChildList = [[
        for (auto child : concreteNode->$(name))
        {
            if (child)
                callback(child);
        }
]],
    Value = "",
}

local function getChildEnumerationCase(schema, class, values)
    local visits = {}
    for _, field in ipairs(class.allFields) do
        table.insert(visits, fill(CHILD_VISIT_BY_KIND[field.kind], getFieldValues(schema, field)))
    end
    values.visits = table.concat(visits)

    if values.visits == "" then
        return fill(CHILD_ENUMERATION_CASE_WITHOUT_CHILDREN, values)
    end
    return fill(CHILD_ENUMERATION_CASE, values)
end

-- Get the functions over a node of `schema` for one of the two kinds of pointer.
--
-- `const` is `"const "` or `""`.
--
local function getNodeFunctions(schema, const)
    local function getValues(class)
        local values = getClassValues(schema, class)
        values.const = const
        return values
    end

    local values = getSchemaValues(schema)
    values.const = const
    local texts = { fill(CAST_FUNCTION, values) }

    values.cases = fillForEach(VISITOR_DISPATCH_CASE, schema.concreteClasses, getValues)
    table.insert(texts, fill(VISITOR_DISPATCH, values))

    local cases = {}
    for _, class in ipairs(schema.concreteClasses) do
        table.insert(cases, getChildEnumerationCase(schema, class, getValues(class)))
    end
    values.cases = table.concat(cases)
    table.insert(texts, fill(CHILD_ENUMERATION, values))

    return table.concat(texts)
end

--
-- # The Class Table
--

local FIELD_INFOS = [[

/// What the schema says about each field that `$(class)` adds to those of its parent.
///
inline const NodeFieldInfo k$(class)FieldInfos[] = {
$(rows)};
]]

local FIELD_INFO_ROW = '    {"$(name)", NodeFieldKind::$(kind), $(childClassIndex)},\n'

local CLASS_TABLE = [[

/// The class table of `$(root)`.
///
inline const NodeClassInfo $(classTable)[] = {
$(rows)};

/// Get what the schema says about the concrete class that has the tag `tag`.
///
inline const NodeClassInfo& getNodeClassInfo($(tagType) tag)
{
    // This array holds, for each tag, the index of its class in the class table.
    static const int kClassIndexByTag[] = {$(classIndices)};

    SLANG_ASSERT(uint32_t(tag) < uint32_t($(tagType)::Count));
    const int classIndex = kClassIndexByTag[uint32_t(tag)];
    return $(classTable)[classIndex];
}
]]

local CLASS_INFO_ROW = "    {\"$(name)\", $(description), $(parentIndex), $(fields), "
    .. "$(firstTag), $(tagCount), $(isAbstract)},\n"

local function getClassTable(schema)
    -- The class table lists the classes in the order of `schema.classes`, and refers to
    -- a class by its index in that order, which C++ counts from 0.
    local indexByClass = {}
    for index, class in ipairs(schema.classes) do
        indexByClass[class] = index - 1
    end

    local texts = {}
    local rows = {}
    for _, class in ipairs(schema.classes) do
        local values = getClassValues(schema, class)
        values.description = class.isAbstract and "nullptr" or getStringLiteral(class.description)
        values.parentIndex = class.parent and indexByClass[class.parent] or -1
        values.firstTag = class.firstConcreteClass.tag
        values.isAbstract = class.isAbstract

        -- C++ has no array without elements, so only a class that adds a field has an
        -- array of `NodeFieldInfo`.
        values.fields = "{}"
        if #class.fields > 0 then
            values.fields = "Slang::makeConstArrayView(k" .. values.class .. "FieldInfos)"
            values.rows = fillForEach(FIELD_INFO_ROW, class.fields, function(field)
                local fieldValues = getFieldValues(schema, field)
                fieldValues.childClassIndex = field.childClass and indexByClass[field.childClass] or -1
                return fieldValues
            end)
            table.insert(texts, fill(FIELD_INFOS, values))
        end

        table.insert(rows, fill(CLASS_INFO_ROW, values))
    end

    local values = getSchemaValues(schema)
    values.rows = table.concat(rows)
    local classIndices = {}
    for _, class in ipairs(schema.concreteClasses) do
        table.insert(classIndices, indexByClass[class])
    end
    values.classIndices = table.concat(classIndices, ", ")
    table.insert(texts, fill(CLASS_TABLE, values))

    return table.concat(texts)
end

--
-- # The Code for a Schema
--

-- Get the C++ code for the node classes of `schema`.
--
-- `schema` is a schema that `defineNodeClasses` of `node-schema.lua` returns. The code
-- holds, in this order: the enumeration of the tags, the classes, the functions `as`,
-- `dispatchByConcreteClass`, and `forEachChild` over a node, and the class table with
-- the function `getNodeClassInfo`.
--
function M.getNodeClassesCode(schema)
    return table.concat({
        getTagEnumeration(schema),
        getClasses(schema),
        getNodeFunctions(schema, ""),
        getNodeFunctions(schema, "const "),
        getClassTable(schema),
    })
end

return M
