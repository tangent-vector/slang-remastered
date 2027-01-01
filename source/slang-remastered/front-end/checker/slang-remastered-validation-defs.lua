-- slang-remastered-validation-defs.lua

--
-- # The Rules of Placement and of Modifiers
--
-- This file states where a declaration of each content class may stand, and which
-- modifiers it may or must carry there. Two rules about modifiers are stated elsewhere,
-- as `checker.md` says: the rule about fixity modifiers, and the table of rates.
-- `checker.md`,
-- beside this file, describes the validation that reads these rules, and
-- `../hir/hir.md` defines the terms *content class*, *leaf content* and *owner*.
--
-- The rules deny by default: a declaration may stand in a scope only when a rule names
-- its content class and the content class of the owner of that scope, and it may carry
-- a modifier there only when that rule lists the class of the modifier. The rules do
-- not cover attributes, which no rule can name.
--
-- A text template that loads this file gets a table with four keys.
--
-- `placementRules` lists the rules for the declarations that have a binding. An entry is
-- a table with the following keys:
--
-- - `class` is the name of a content class. The rule applies to a declaration whose leaf
--   content has that class, or a class that it contains.
-- - `owner` is the name of a content class. The rule applies to a declaration in a
--   scope whose owner has that class, or a class that it contains.
-- - `allowed` lists the names of the modifier classes that the declaration may carry.
--   Each is a concrete class: the declaration may carry a modifier whose class is one
--   of the listed classes itself.
-- - `required` lists the names of the modifier classes that the declaration must carry,
--   each of which is in `allowed` as well.
--
-- No two entries apply to the same declaration.
--
-- `headRules` lists the rules for the declarations of the head of a source unit, which
-- have no binding. An entry has the key `nodeClass`, which is the name of the node class
-- of the declaration, and the key `allowed`, which is as it is in a placement rule.
--
-- `exclusiveModifierClasses` lists the names of the modifier classes that are
-- *exclusive*: a declaration may carry at most one modifier of an exclusive class. The
-- class can be abstract, and the limit then covers the modifiers of every class that it
-- contains.
--
-- `spellingsOfRequiredModifiers` lists the modifier classes that some rule requires. An
-- entry has the key `modifierClass`, which is the name of the class, and the key
-- `spelling`, which is the text that a diagnostic shows for the missing modifier.
--

local declSchema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
local cstSchema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")

--
-- ## The Rules
--
-- The tables of this section are the part of this file that a change to the language
-- edits. The specification does not state the rules of placement and of modifiers yet,
-- so these tables are their only statement.
--
-- Each entry of `placements` gives the rules for one content class, as a list in which
-- each item names the owners that the item covers. `in_` takes the names of the owner
-- classes and returns a function, which takes the modifier classes and returns the
-- item:
-- `in_("NominalType", "Extension") { allowed = { ... }, required = { ... } }`.
--
-- A nominal type declaration, which is a `struct` declaration or an `enum` declaration,
-- may hold the same declarations whichever of the two it is, apart from fields and
-- cases, so the rules name the class `NominalType` as their owner. Two rules name one
-- of the two alone: only a struct holds fields, and only an enum holds cases.
--

local function in_(...)
    local owners = { ... }
    return function(modifiers)
        return {
            owners = owners,
            allowed = modifiers.allowed or {},
            required = modifiers.required or {},
        }
    end
end

local visibility = "VisibilityModifier"
local fixity = "FixityModifier"
local static = "StaticModifier"
local rate = "RateModifier"

-- A *storage rate* is a rate that says which unit of execution the storage of a
-- variable belongs to: `Strand`, `Group` or `Global`. A variable that has a storage
-- rate stands at module scope without `static`, and in a nominal type declaration or
-- an extension only with it.
--
local placementsOfVariableWithStorageRate = {
    in_("Module") { allowed = { visibility, rate } },
    in_("NominalType", "Extension") { allowed = { visibility, rate, static }, required = { static } },
}

-- Inside a nominal type declaration, an interface or an extension, a constant may
-- carry `static`, which changes nothing about it.
--
local placementsOfConstant = {
    in_("Module") { allowed = { visibility, rate } },
    in_("NominalType", "Interface", "Extension") { allowed = { visibility, rate, static } },
}

local placements = {
    --
    -- Callables
    --

    { class = "Func",
        in_("Module") { allowed = { visibility, fixity } },
        in_("NominalType", "Interface", "Extension") { allowed = { visibility, fixity, static } },
    },
    { class = "EntryPoint",
        in_("Module") { allowed = { visibility } },
    },

    -- A constructor and a subscript add no name to their scope, so neither takes a
    -- visibility modifier.
    --
    { class = "Constructor",
        in_("NominalType", "Interface", "Extension") {},
    },
    { class = "Subscript",
        in_("NominalType", "Interface", "Extension") {},
    },
    { class = "Property",
        in_("NominalType", "Interface", "Extension") { allowed = { visibility } },
    },
    { class = "Accessor",
        in_("Property", "Subscript") {},
    },

    --
    -- Types
    --

    { class = "NominalType",
        in_("Module", "NominalType", "Extension") { allowed = { visibility } },
    },
    { class = "TypeAlias",
        in_("Module", "NominalType", "Extension") { allowed = { visibility } },
    },
    { class = "Interface",
        in_("Module") { allowed = { visibility } },
    },

    -- An extension adds no name to its scope, so it takes no visibility modifier.
    --
    { class = "Extension",
        in_("Module") {},
    },
    { class = "AssociatedType",
        in_("Interface") { allowed = { visibility } },
    },
    { class = "EnumCase",
        in_("Enum") { allowed = { visibility } },
    },

    --
    -- Bindings That the Source Text Does Not Declare
    --
    -- The collection creates the conforming type and the self witness parameter of an
    -- interface, each conformance requirement of an interface, and each conformance of
    -- a nominal type declaration or of an extension, each only in a scope of the
    -- declaration that states it, so no program can break these four rules. They are
    -- here because the validation judges every binding and denies by default: without a
    -- rule, it would report each interface, each base of an interface or of an
    -- associated type, and each base of a nominal type declaration or of an extension.
    --

    { class = "ConformingTypeParam",
        in_("Interface") {},
    },
    { class = "WitnessParam",
        in_("Interface") {},
    },
    { class = "ConformanceRequirement",
        in_("Interface") {},
    },
    { class = "Conformance",
        in_("NominalType", "Extension") {},
    },

    --
    -- Parameters
    --
    -- The rate of a parameter of an entry point says where the value of the parameter
    -- comes from. No other parameter has a rate.
    --

    { class = "Param",
        in_("Func", "Constructor", "Subscript", "Accessor") {},
        in_("EntryPoint") { allowed = { rate } },
    },
    { class = "GenericParam",
        in_("Generic") {},
    },

    --
    -- Variables
    --
    -- The keyword and the rate of a variable declaration decide its content class, so a
    -- rule here speaks of the rate modifier only to allow it: a class that a rate
    -- modifier leads to allows the modifier wherever the class may stand.
    --

    { class = "Field",
        in_("Struct") { allowed = { visibility } },
    },
    { class = "StrandVar", table.unpack(placementsOfVariableWithStorageRate) },
    { class = "GroupSharedVar", table.unpack(placementsOfVariableWithStorageRate) },
    { class = "GlobalVar", table.unpack(placementsOfVariableWithStorageRate) },
    { class = "CompileTimeConstant", table.unpack(placementsOfConstant) },
    { class = "LinkTimeConstant", table.unpack(placementsOfConstant) },
    { class = "ProgramParam",
        in_("Module") { allowed = { visibility } },
    },
    { class = "SpecializationConstant",
        in_("Module") { allowed = { visibility, rate } },
    },
}

-- Of the declarations of the head of a source unit, only an `import` takes a modifier:
-- a visibility modifier says whether the module passes the imported names on.
--
local heads = {
    { nodeClass = "ModuleDeclaration" },
    { nodeClass = "ImplementingDeclaration" },
    { nodeClass = "IncludeDeclaration" },
    { nodeClass = "ImportDeclaration", allowed = { visibility } },
}

local exclusiveModifierClasses = { rate, visibility, fixity, static }

local spellingsOfRequiredModifiers = {
    { modifierClass = static, spelling = "static" },
}

--
-- ## Listing the Rules
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from the tables above, and checks each rule on the way.
--

local nodeClassesByName = {}
for _, class in ipairs(cstSchema.classes) do
    nodeClassesByName[class.name] = class
end

-- Is the node class `class` the class with the name `outerName`, or a class that it
-- contains?
--
local function isNodeClassWithin(class, outerName)
    while class do
        if class.name == outerName then
            return true
        end
        class = class.parent
    end
    return false
end

-- Check that each name of `names` is the name of a modifier class that a rule can name:
-- a class of modifiers other than attributes. When `mustBeConcrete` holds, check as
-- well that each class is concrete. `context` says where the names stand, for the
-- message of a failed check.
--
local function checkModifierClasses(names, context, mustBeConcrete)
    for _, name in ipairs(names) do
        local class = nodeClassesByName[name]
        assert(class and isNodeClassWithin(class, "Modifier") and name ~= "Attribute",
            context .. " names `" .. tostring(name) .. "`, which is not a modifier class that a rule can name")
        assert(not (mustBeConcrete and class.isAbstract),
            context .. " names `" .. tostring(name) .. "`, which is an abstract class")
    end
end

-- Does `spellingsOfRequiredModifiers` have an entry for the modifier class with the name
-- `name`?
--
local function hasSpellingOfRequiredModifier(name)
    for _, entry in ipairs(spellingsOfRequiredModifiers) do
        if entry.modifierClass == name then
            return true
        end
    end
    return false
end

-- Do the content classes with the names `firstName` and `secondName` share a class:
-- is one of them the other, or a class that the other contains?
--
local function doContentClassesOverlap(firstName, secondName)
    local function isWithin(name, outerName)
        local class = declSchema.classesByName[name]
        while class do
            if class.name == outerName then
                return true
            end
            class = class.parent
        end
        return false
    end
    return isWithin(firstName, secondName) or isWithin(secondName, firstName)
end

local placementRules = {}
for _, placement in ipairs(placements) do
    assert(declSchema.classesByName[placement.class],
        "a placement names the content class `" .. tostring(placement.class) .. "`, which the schema lacks")
    for _, item in ipairs(placement) do
        local context = "a placement of `" .. placement.class .. "`"
        checkModifierClasses(item.allowed, context, true)
        checkModifierClasses(item.required, context, true)

        -- A required modifier is an allowed one, and a diagnostic has to be able to
        -- name it.
        --
        for _, requiredName in ipairs(item.required) do
            local isAllowed = false
            for _, allowedName in ipairs(item.allowed) do
                isAllowed = isAllowed or allowedName == requiredName
            end
            assert(isAllowed, context .. " requires `" .. requiredName .. "`, and does not allow it")
            assert(hasSpellingOfRequiredModifier(requiredName),
                context .. " requires `" .. requiredName .. "`, which has no spelling for a diagnostic")
        end

        for _, owner in ipairs(item.owners) do
            assert(declSchema.classesByName[owner],
                context .. " names the owner `" .. tostring(owner) .. "`, which the schema lacks")

            -- The validation judges a declaration by the one rule that applies to it,
            -- so two rules for one declaration would hide a contradiction.
            --
            for _, rule in ipairs(placementRules) do
                local appliesToSameDeclaration =
                    doContentClassesOverlap(rule.class, placement.class) and
                    doContentClassesOverlap(rule.owner, owner)
                assert(not appliesToSameDeclaration,
                    "two placement rules apply to `" .. placement.class .. "` in `" .. owner .. "`")
            end
            table.insert(placementRules, {
                class = placement.class,
                owner = owner,
                allowed = item.allowed,
                required = item.required,
            })
        end
    end
end

local headRules = {}
for _, head in ipairs(heads) do
    local class = nodeClassesByName[head.nodeClass]
    assert(class and isNodeClassWithin(class, "Declaration"),
        "a rule for the head names `" .. tostring(head.nodeClass) .. "`, which is not a class of declarations")
    local allowed = head.allowed or {}
    checkModifierClasses(allowed, "the rule for `" .. head.nodeClass .. "`", true)
    table.insert(headRules, { nodeClass = head.nodeClass, allowed = allowed })
end

checkModifierClasses(exclusiveModifierClasses, "the list of exclusive modifier classes", false)
for _, entry in ipairs(spellingsOfRequiredModifiers) do
    checkModifierClasses({ entry.modifierClass }, "the list of spellings of required modifiers", true)
end

return {
    placementRules = placementRules,
    headRules = headRules,
    exclusiveModifierClasses = exclusiveModifierClasses,
    spellingsOfRequiredModifiers = spellingsOfRequiredModifiers,
}
