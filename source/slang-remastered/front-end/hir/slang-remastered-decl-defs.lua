-- slang-remastered-decl-defs.lua

--
-- # The Content Classes of Declarations
--
-- This file is the schema of the declarations of the HIR of the remastered front end. It
-- states which content classes there are, which scopes a content of each class holds,
-- which analyses there are and which declarations each of them is about, and which
-- content class a variable declaration has, and no other file states any of these.
-- `hir.md`, beside this file, defines the terms *binding*, *content*, *content class*,
-- *scope*, *analysis* and *rate*, and `../front-end.md` defines the term *text template*.
--
-- A text template that loads this file gets a table with five keys.
--
-- `classes` lists every content class, in an order in which each class is directly
-- followed by the classes that it contains, and `classesByName` holds the same entries
-- by their names. An entry is a table with the following keys:
--
-- - `name` is the name of the class, which begins with an upper-case letter and consists
--   of letters and digits.
-- - `parent` is the entry of the class that the class is a member of, or `nil`.
-- - `isAbstract` says whether the class has members. No content has an abstract class
--   as its class.
-- - `description` is a noun phrase without an article that names a declaration of the
--   class in a message for a person, such as `function`. Only a concrete class has one.
-- - `descriptionAsContainer` is a noun phrase with an article that names a declaration
--   of the class as the place in which another declaration stands, such as
--   `an 'enum' declaration`. Only a class whose member scope holds the declarations of
--   a declaration body, or of a module, has one.
-- - `hasParameterScope` and `hasMemberScope` say which scopes a content of the class
--   holds.
-- - `isOverloadable` says whether several declarations of the class can share a name in
--   one scope, as functions can.
-- - `denotesType` says whether a reference to a declaration of the class is a type.
-- - `analyses` holds, under the name of each analysis that computes a fact about a
--   declaration of the class, the value `true`.
-- - `containedClassCount` is the number of classes that the class contains, without the
--   class itself.
--
-- `analyses` lists the analyses. An entry is a table with the key `name`, which is the
-- name of the analysis.
--
-- `rates` lists the rates that a rate modifier can name. An entry is a table with the
-- following keys:
--
-- - `name` is the name of the rate, as it stands after the `@` of a rate modifier.
-- - `classOfLet`, `classOfVar` and `classOfParam` are each the name of the content class
--   of a variable declaration that has the keyword `let`, `var` or `param` and a rate
--   modifier of this rate, or `nil` when the language has no such declaration.
-- - `isRateOfEntryPointParameter` says whether a parameter of an entry point can have
--   the rate.
--
-- `withoutRate` is a table with the keys `classOfLet`, `classOfVar` and `classOfParam`,
-- which give the content class of a variable declaration that has no rate modifier.
--

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the language edits. Each
-- definition is a table with a key `class`, which is the name of the class:
--
-- - A definition with further definitions as its positional entries defines an abstract
--   class, and those entries define its members.
-- - Any other definition defines a concrete class, and has a `description`.
--
-- A definition of a concrete class can have `scopes`, which lists the scopes that a
-- content of the class holds: `"parameter"`, `"member"`, or both. It can also have
-- `descriptionAsContainer`, `isOverloadable`, and `denotesType`.
--
-- A definition can have `analyses`, which lists the names of the analyses that compute a
-- fact about a declaration of the class. A class also has the analyses of the class that
-- it is a member of.
--
-- The classes follow the declarations of the grammar, in `spec/specification/parsing.md`,
-- and their names follow the nonterminals of the grammar, with the abbreviations `Func`,
-- `Param` and `Var`. Three groups of classes follow something other than one nonterminal:
--
-- - `Generic` is the class of the content that a generic parameters clause adds around
--   the content of a declaration.
-- - `LocalBinding` is the class of a variable that a statement of a function body
--   declares.
-- - The members of `Var` are the categories of variable. The grammar has one form for
--   every variable declaration outside a function body, and `rates`, below, states how
--   the keyword and the rate modifier of a declaration decide its category.
--
local definitions = {
    { class = "Module", description = "module", descriptionAsContainer = "a module", scopes = { "member" } },
    { class = "Generic", description = "generic declaration", scopes = { "parameter" } },

    { class = "Struct", description = "struct", descriptionAsContainer = "a 'struct' declaration", scopes = { "member" }, denotesType = true },
    { class = "Enum", description = "enum", descriptionAsContainer = "an 'enum' declaration", scopes = { "member" }, denotesType = true },
    { class = "Interface", description = "interface", descriptionAsContainer = "an 'interface' declaration", scopes = { "member" }, denotesType = true },
    { class = "Extension", description = "extension", descriptionAsContainer = "an 'extension' declaration", scopes = { "member" } },
    { class = "AssociatedType", description = "associated type", denotesType = true },
    { class = "TypeAlias", description = "type alias", denotesType = true, analyses = { "Signature" } },
    { class = "EnumCase", description = "enum case", analyses = { "Signature" } },

    { class = "Func", description = "function", scopes = { "parameter" }, isOverloadable = true, analyses = { "Signature", "Body" } },
    { class = "EntryPoint", description = "entry point", scopes = { "parameter" }, analyses = { "Signature", "Body" } },
    { class = "Constructor", description = "constructor", scopes = { "parameter" }, isOverloadable = true, analyses = { "Signature", "Body" } },
    { class = "Property", description = "property", scopes = { "member" }, analyses = { "Signature" } },
    { class = "Subscript", description = "subscript", scopes = { "parameter", "member" }, isOverloadable = true, analyses = { "Signature" } },
    { class = "Accessor",
        { class = "GetAccessor", description = "'get' accessor", scopes = { "parameter" } },
        { class = "SetAccessor", description = "'set' accessor", scopes = { "parameter" } },
        { class = "RefAccessor", description = "'ref' accessor", scopes = { "parameter" } },
    },

    { class = "GenericParam",
        { class = "GenericTypeParam", description = "generic type parameter", denotesType = true },
        { class = "GenericValueParam", description = "generic value parameter" },
        { class = "GenericPackParam", description = "generic pack parameter", denotesType = true },
    },

    { class = "Var", analyses = { "Signature", "Initializer" },
        { class = "Field", description = "field" },
        { class = "Param", description = "parameter" },
        { class = "GlobalVar", description = "global variable" },
        { class = "ProgramParam", description = "program parameter" },
        { class = "SpecializationConstant", description = "specialization constant" },
        { class = "StrandVar", description = "per-strand variable" },
        { class = "GroupSharedVar", description = "group-shared variable" },
        { class = "CompileTimeConstant", description = "compile-time constant" },
        { class = "LinkTimeConstant", description = "link-time constant" },

        -- A variable declaration whose keyword and rate modifier state no category of
        -- the language, such as `@Compile var`. The class lets such a declaration have
        -- a binding, so that a use of its name finds a declaration.
        { class = "ErrorVar", description = "erroneous variable" },
    },

    -- A variable that a statement of a function body declares. The checker creates the
    -- binding of such a variable while it checks the body, and the body holds what the
    -- checker knows about the variable, so the class has no analysis.
    { class = "LocalBinding", description = "local variable" },
}

--
-- ## The Analyses
--
-- `Signature` computes the type that a declaration states for what it declares: the
-- function type of a callable, the type of a variable or of a property, the type that a
-- type alias names, the type of an enum case, and the type of the elements of a
-- subscript.
--
-- `Initializer` computes the checked form of the initial value of a variable, or of the
-- default value of a parameter, and `Body` the checked form of the body of a function,
-- of an entry point or of a constructor. The fact of either is no body node when the
-- declaration has no such part.
--
local analyses = {
    { name = "Signature" },
    { name = "Initializer" },
    { name = "Body" },
}

local analysesByName = {}
for _, analysis in ipairs(analyses) do
    assert(analysesByName[analysis.name] == nil, "two analyses have the name `" .. analysis.name .. "`")
    analysesByName[analysis.name] = analysis
end

--
-- ## The Rates
--
-- The table follows the section on variables of the grammar: the rate of a `let` or a
-- `var` says when its value is known, or which unit of execution its storage belongs
-- to, and a `param` is a specialization constant when it has the rate `Specialize`.
--
local rates = {
    { name = "Compile", classOfLet = "CompileTimeConstant" },
    { name = "Link", classOfLet = "LinkTimeConstant" },
    { name = "Strand", classOfLet = "StrandVar", classOfVar = "StrandVar" },
    { name = "Group", classOfLet = "GroupSharedVar", classOfVar = "GroupSharedVar" },
    { name = "Global", classOfLet = "GlobalVar", classOfVar = "GlobalVar" },
    { name = "Specialize", classOfParam = "SpecializationConstant" },
    { name = "Uniform", isRateOfEntryPointParameter = true },
}

local withoutRate = { classOfLet = "Field", classOfVar = "Field", classOfParam = "ProgramParam" }

--
-- ## Listing the Classes
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from the tables above, and checks each definition on the way.
--

local classes = {}
local classesByName = {}

-- Add the class that `definition` defines, as a member of `parent`, and then the
-- classes that the positional entries of `definition` define.
--
-- The function adds a class to `classes`, and then calls itself for each member of the
-- class before it returns. A class and the classes that it contains are therefore
-- consecutive entries of `classes`.
--
local function addClass(definition, parent)
    local class = {
        name = definition.class,
        parent = parent,
        isAbstract = #definition > 0,
        description = definition.description,
        descriptionAsContainer = definition.descriptionAsContainer,
        hasParameterScope = false,
        hasMemberScope = false,
        isOverloadable = definition.isOverloadable == true,
        denotesType = definition.denotesType == true,
        analyses = {},
    }
    assert(type(class.name) == "string" and class.name:find("^%u%w*$"),
        "a definition of the declaration schema has the name " .. tostring(class.name) ..
        ", which is not an upper-case letter followed by letters and digits")
    assert(classesByName[class.name] == nil, "two content classes have the name `" .. class.name .. "`")
    assert(class.isAbstract == (class.description == nil),
        "content class `" .. class.name .. "`: exactly the concrete classes have a description")
    classesByName[class.name] = class

    -- Only a content of a concrete class exists, so only a concrete class holds scopes.
    --
    assert(not (class.isAbstract and definition.scopes),
        "content class `" .. class.name .. "` is abstract, and lists scopes")
    for _, scope in ipairs(definition.scopes or {}) do
        if scope == "parameter" then
            class.hasParameterScope = true
        elseif scope == "member" then
            class.hasMemberScope = true
        else
            error("content class `" .. class.name .. "` lists the scope `" .. tostring(scope) .. "`")
        end
    end
    assert(not class.descriptionAsContainer or class.hasMemberScope,
        "content class `" .. class.name .. "` is described as a container, and has no member scope")

    -- A class has the analyses of the class that it is a member of, and its own.
    --
    if parent then
        for analysisName in pairs(parent.analyses) do
            class.analyses[analysisName] = true
        end
    end
    for _, analysisName in ipairs(definition.analyses or {}) do
        assert(analysesByName[analysisName],
            "content class `" .. class.name .. "` lists the analysis `" .. tostring(analysisName) .. "`")
        class.analyses[analysisName] = true
    end

    table.insert(classes, class)
    local classCountBeforeMembers = #classes
    for _, memberDefinition in ipairs(definition) do
        addClass(memberDefinition, class)
    end
    class.containedClassCount = #classes - classCountBeforeMembers
end

for _, definition in ipairs(definitions) do
    addClass(definition, nil)
end

-- A rate names the content class of a variable declaration, which has to be a concrete
-- class that the class `Var` contains.
--
local function checkVariableClass(className, what)
    local class = classesByName[className]
    assert(class and not class.isAbstract and class.parent == classesByName["Var"],
        what .. " names `" .. tostring(className) .. "`, which is not a category of variable")
end
for _, key in ipairs({ "classOfLet", "classOfVar", "classOfParam" }) do
    checkVariableClass(withoutRate[key], "`withoutRate." .. key .. "`")
    for _, rate in ipairs(rates) do
        if rate[key] then
            checkVariableClass(rate[key], "the rate `" .. rate.name .. "`")
        end
    end
end

return {
    classes = classes,
    classesByName = classesByName,
    analyses = analyses,
    rates = rates,
    withoutRate = withoutRate,
}
