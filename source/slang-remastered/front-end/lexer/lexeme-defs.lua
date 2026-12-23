-- lexeme-defs.lua

--
-- # The Kinds and Classes of Lexeme
--
-- This file is the schema of the lexemes that the lexer of the remastered front end
-- distinguishes. It states which lexeme kinds there are and which lexeme classes group
-- them, and no other file states either. `lexer.md`, beside this file, defines the terms
-- *lexeme kind* and *lexeme class*.
--
-- The file returns a table with two fields, from which the templates in
-- `slang-remastered-lexeme-kinds.h` generate C++ declarations:
--
-- - `kinds` lists every lexeme kind, in the order in which this file defines the kinds.
--   Each entry has the fields `name` and `description`.
-- - `classes` lists every lexeme class, in the order in which this file defines the
--   classes. Each entry has the fields `name`, `firstKind` and `kindCount`.
--
-- The kinds of a class are consecutive entries of `kinds`: `firstKind` is the first of
-- those entries, and `kindCount` is their number.
--

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the lexer edits. It is a list
-- of definitions, and each definition is a table of one of two forms:
--
-- - A table with a field `kind` defines the lexeme kind of that name. Its field
--   `description` is the phrase by which a message for a user names a lexeme of the kind.
-- - A table with a field `class` defines the lexeme class of that name. Its other entries
--   are the definitions of the members of the class: the kinds that the class holds
--   directly, and the classes that are parts of it.
--
-- The names and the nesting follow the lexical grammar of the specification, in
-- `spec/specification/lexical.md`. A kind or a class has the name of a nonterminal of that
-- grammar, and a class holds the nonterminals that are the alternatives of its own
-- nonterminal: `Whitespace` holds `HorizontalSpace` and `LineBreak` because the grammar
-- has the production `Whitespace => HorizontalSpace | LineBreak`.
--
-- The kinds of `Punctuation` are the exception. The grammar gives each of them as a
-- spelling and has no nonterminal for it, so the kind has a name that describes the
-- spelling, as `Underscore` does for `_`.
--
-- A new definition can go at any position among the members of its class, because
-- nothing depends on the order of the kinds within a class.
--
local definitions = {
    { class = "Trivia",
        { class = "Whitespace",
            { kind = "HorizontalSpace", description = "horizontal space" },
            { kind = "LineBreak", description = "line break" },
        },
        { class = "Comment",
            { kind = "LineComment", description = "line comment" },
            { kind = "DocLineComment", description = "documentation line comment" },
        },
    },
    { class = "Token",
        { kind = "Identifier", description = "identifier" },
        { class = "Punctuation",
            { kind = "Underscore", description = "'_'" },
        },
    },
}

--
-- ## Listing the Kinds and the Classes
--
-- The templates need the kinds as one list, and each class as a range of that list. We
-- get both from one walk over the definitions, in the order in which this file gives
-- them. The walk appends each kind to `kinds` when it reaches the definition of the kind.
-- It visits every member of a class before it visits the definition that follows the
-- class, so the kinds that it appends while it visits the members of a class are
-- consecutive, and they are exactly the kinds of that class.
--
local kinds = {}
local classes = {}

-- `addClass` and `addDefinition` call each other, so we declare `addDefinition` before
-- the function that calls it first.
local addDefinition

-- Append the lexeme kind that `definition` defines to `kinds`.
local function addKind(definition)
    -- We check for the description here, where the message can name the kind that lacks
    -- one. Without the check, the template that writes the descriptions would stop the
    -- build with a message about a `nil` value.
    assert(
        type(definition.description) == "string",
        "the lexeme kind " .. definition.kind .. " has no description")

    table.insert(kinds, { name = definition.kind, description = definition.description })
end

-- Append the lexeme class that `definition` defines to `classes`, and add the
-- definitions of its members.
local function addClass(definition)
    local class = { name = definition.class }
    table.insert(classes, class)

    -- The kinds of the class are the kinds that the walk appends to `kinds` while it
    -- visits the members, so we count the kinds before and after that visit.
    local kindCountBeforeMembers = #kinds
    for _, memberDefinition in ipairs(definition) do
        addDefinition(memberDefinition)
    end
    class.kindCount = #kinds - kindCountBeforeMembers

    -- The generated code identifies a class by its first kind, so a class that holds no
    -- kind cannot be generated. Such a class would also be one that no lexeme belongs to.
    assert(class.kindCount > 0, "the lexeme class " .. class.name .. " holds no lexeme kind")
    class.firstKind = kinds[kindCountBeforeMembers + 1]
end

-- Add the lexeme kind or the lexeme class that `definition` defines, by its form.
function addDefinition(definition)
    if definition.kind then
        addKind(definition)
    elseif definition.class then
        addClass(definition)
    else
        error("a definition of the lexeme schema has neither a field `kind` nor a field `class`")
    end
end

for _, definition in ipairs(definitions) do
    addDefinition(definition)
end

return {
    kinds = kinds,
    classes = classes,
}
