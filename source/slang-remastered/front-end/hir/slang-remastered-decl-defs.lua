-- slang-remastered-decl-defs.lua

--
-- # The Content Classes of Declarations
--
-- This file is the schema of the declarations of the HIR of the remastered front end. It
-- states which content classes there are, which scopes a content of each class holds,
-- which analyses there are and which declarations each of them is about, and which
-- content class a variable declaration has. The build generates code from this file
-- alone, and `hir.md` repeats its tables for a reader.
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
-- - `hasParameterScope` and `hasMemberScope` say which scopes a content of the class
--   holds.
-- - `hasNamedMembers` says whether the member scope of a content of the class holds
--   the declarations of a declaration body or of a module, which a name can refer to.
--   The member scope of a property or of a subscript holds accessors, which no name
--   refers to.
-- - `descriptionAsContainer` is a noun phrase with an article that names a declaration
--   of the class as what holds another declaration, such as `an 'enum' declaration`.
--   Exactly the classes with named members have one.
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
-- `definitions`, `analyses`, `rates` and `withoutRate` are the parts of this file that
-- a change to the language edits. Each
-- definition is a table with a key `class`, which is the name of the class:
--
-- - A definition with further definitions as its positional entries defines an abstract
--   class, and those entries define its members.
-- - Any other definition defines a concrete class, and has a `description`.
--
-- A definition of a concrete class can have `scopes`, which lists the scopes that a
-- content of the class holds: `"parameter"`, `"member"`, or both. It can also have
-- `hasNamedMembers`, `descriptionAsContainer`, `isOverloadable`, and `denotesType`.
--
-- A definition can have `analyses`, which lists the names of the analyses that compute a
-- fact about a declaration of the class. A class also has the analyses of the class that
-- it is a member of.
--
-- The classes follow the declarations of the grammar, in `spec/specification/parsing.md`,
-- and their names follow the nonterminals of the grammar, with the abbreviations `Func`,
-- `Param` and `Var`. Nine groups of classes follow something other than one nonterminal:
--
-- - `NominalType` holds the classes of the *nominal type declarations*: a `struct`
--   declaration and an `enum` declaration. Each declares a type of its own, which is
--   distinct from the type that any other nominal type declaration declares. The class
--   is there for the rules that the two share: how a base states a conformance, what
--   the name `This` means inside the declaration, and which members, other than the
--   fields of a struct and the cases of an enum, the declaration may hold. A rule that
--   names this class covers both.
-- - `ConformingTypeParam` is the class of the type that conforms to an interface, as
--   the declarations of the interface see it. The source text does not declare it.
-- - `Conformance` is the class of one conformance that a declaration states: one base
--   of the bases clause of a nominal type declaration or of an extension.
-- - `ConformanceRequirement` is the class of the conformance requirement that one
--   base states inside an interface: a base of the interface, or a base of one of
--   its associated types. A base of the interface itself requires that the
--   conforming type conform to the interface of the base, and a base of an
--   associated type requires that the type which satisfies the associated type
--   conform to it.
-- - `WitnessParam` is the class of a witness parameter, which takes a witness that a
--   type conforms to an interface. A constraint of a generic declaration has one,
--   which is a generic parameter of its own: the constraint that a generic type
--   parameter states after its name, and the constraint of a `where` clause that
--   states a conformance proposition. An interface has one as well, its self witness
--   parameter, for the type that conforms to it. The class stands under
--   `GenericParam` for the witness parameter of a constraint. A binding of the
--   class is a generic parameter only in the parameter scope of a generic content,
--   and `isSelfWitnessParam` tells the witness parameter of a constraint from the
--   self witness parameter of an interface.
-- - `Generic` is the class of the content that a generic parameters clause adds around
--   the content of a declaration.
-- - `LocalBinding` is the class of a variable that a statement of a function body
--   declares.
-- - `GetAccessor`, `SetAccessor` and `RefAccessor` are the classes of an accessor
--   declaration, by its keyword.
-- - The members of `Var` are the categories of variable. The grammar writes a variable
--   declaration outside a function body with one of the keywords `let`, `var` and
--   `param`, and `rates`, below, states how the keyword and the rate modifier of such a
--   declaration decide its category. A parameter of a function, or of another
--   declaration that takes parameters, has no keyword, and has the class `Param`.
--
local definitions = {
    { class = "Module", description = "module", descriptionAsContainer = "a module", scopes = { "member" }, hasNamedMembers = true },
    { class = "Generic", description = "generic declaration", scopes = { "parameter" } },

    { class = "NominalType",
        { class = "Struct", description = "struct", descriptionAsContainer = "a 'struct' declaration", scopes = { "member" }, hasNamedMembers = true, denotesType = true },
        { class = "Enum", description = "enum", descriptionAsContainer = "an 'enum' declaration", scopes = { "member" }, hasNamedMembers = true, denotesType = true },
    },
    { class = "Interface", description = "interface", descriptionAsContainer = "an 'interface' declaration", scopes = { "parameter", "member" }, hasNamedMembers = true, denotesType = true },
    { class = "Extension", description = "extension", descriptionAsContainer = "an 'extension' declaration", scopes = { "member" }, hasNamedMembers = true, analyses = { "ExtendedType" } },
    { class = "AssociatedType", description = "associated type", denotesType = true },
    { class = "ConformanceRequirement", description = "conformance requirement", analyses = { "Signature" } },
    { class = "ConformingTypeParam", description = "conforming type of an interface", denotesType = true },
    { class = "Conformance", description = "conformance", analyses = { "ConformanceTarget", "Satisfaction" } },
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
        { class = "GenericValueParam", description = "generic value parameter", analyses = { "Signature" } },
        { class = "GenericPackParam", description = "generic pack parameter", denotesType = true },
        { class = "WitnessParam", description = "generic constraint", analyses = { "Signature" } },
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
-- `Signature` computes the type of what a declaration declares: the function type of a
-- callable, the type of a variable or of a property, the type that a type alias names,
-- the type of an enum case, the type of the elements of a subscript, and the type of
-- a generic value parameter. A declaration states most of these types. A variable
-- that states none has the type of its initial value, and an enum case has the type
-- of its enum. The fact about a witness parameter is the proposition that a witness
-- for the parameter proves, which is the classifier of such a witness. The fact about
-- a conformance requirement is the proposition that its base states, which is the
-- classifier of a witness that satisfies the requirement.
--
-- `Initializer` computes the checked form of the initial value of a variable, or of the
-- default value of a parameter, and `Body` the checked form of the body of a function,
-- of an entry point or of a constructor. The fact of either is no body node when the
-- declaration has no such part, and the fact of `Body` is none either when the
-- checker has reported that it does not check the body.
--
-- `ExtendedType` computes the *extended type* of an extension: the nominal type that
-- the term before the bases clause of the extension names, in terms of the generic
-- parameters of a generic extension.
--
-- `ConformanceTarget` computes the *target* of a conformance, which is the proposition
-- that the conformance states: that the type of the stating declaration of the
-- conformance conforms to the interface that the base names. For a conformance that an
-- extension states, that type is the fact of `ExtendedType` about the extension, so
-- `ExtendedType` stands before `ConformanceTarget` in the list.
--
-- `Satisfaction` computes what satisfies one requirement of the interface of that
-- proposition for the conforming type:
--
-- - For a requirement that is a function, a function that is a member of the type or of
--   the extension that states the conformance
-- - For an associated type, a type
-- - For a conformance requirement, a witness
--
-- It is the one analysis with several facts about a declaration: one for each
-- requirement of the interface, and one for each requirement of the interface of each
-- implied conformance that the conformance leads to, which `hir.md` describes. The
-- requirements of the first kind are those of the interface in the fact of
-- `ConformanceTarget`, so `ConformanceTarget` stands before `Satisfaction` in the list.
-- The interface of an implied conformance is the one in the fact of `Signature` about a
-- conformance requirement, and `Signature` stands before both.
--
local analyses = {
    { name = "Signature" },
    { name = "Initializer" },
    { name = "Body" },
    { name = "ExtendedType" },
    { name = "ConformanceTarget" },
    { name = "Satisfaction" },
}

local analysesByName = {}
for _, analysis in ipairs(analyses) do
    assert(analysesByName[analysis.name] == nil, "two analyses have the name `" .. analysis.name .. "`")
    analysesByName[analysis.name] = analysis
end

--
-- ## The Rates
--
-- The rate of a `let` or a `var` says when its value is known, or which unit of
-- execution its storage belongs to, and a `param` is a specialization constant when it
-- has the rate `Specialize`. The specification does not state the rates yet, so this
-- table is their only statement.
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

local classHierarchy = require("source/slang-remastered/front-end/hir/slang-remastered-class-hierarchy.lua")

-- Fill in the fields of the content class `class` that the entry `definition` of
-- `definitions` states, for `classHierarchy.listClasses`.
--
local function completeClass(class, definition)
    class.description = definition.description
    class.descriptionAsContainer = definition.descriptionAsContainer
    class.hasParameterScope = false
    class.hasMemberScope = false
    class.hasNamedMembers = definition.hasNamedMembers == true
    class.isOverloadable = definition.isOverloadable == true
    class.denotesType = definition.denotesType == true
    class.analyses = {}
    assert(class.isAbstract == (class.description == nil),
        "content class `" .. class.name .. "`: exactly the concrete classes have a description")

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
    assert(not class.hasNamedMembers or class.hasMemberScope,
        "content class `" .. class.name .. "` has named members, and has no member scope")

    -- A diagnostic names a declaration as a container when it reports a declaration
    -- that stands in its body, so the classes with named members are the ones that
    -- need the description.
    --
    assert(class.hasNamedMembers == (class.descriptionAsContainer ~= nil),
        "content class `" .. class.name .. "`: exactly the classes with named members are described as containers")

    -- A class has the analyses of the class that it is a member of, and its own.
    --
    if class.parent then
        for analysisName in pairs(class.parent.analyses) do
            class.analyses[analysisName] = true
        end
    end
    for _, analysisName in ipairs(definition.analyses or {}) do
        assert(analysesByName[analysisName],
            "content class `" .. class.name .. "` lists the analysis `" .. tostring(analysisName) .. "`")
        class.analyses[analysisName] = true
    end
end

local classes, classesByName = classHierarchy.listClasses(
    definitions,
    { schema = "the declaration schema", classes = "content classes" },
    completeClass)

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
