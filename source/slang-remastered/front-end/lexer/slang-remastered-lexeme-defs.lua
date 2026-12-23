-- slang-remastered-lexeme-defs.lua

--
-- # The Kinds and Classes of Lexeme
--
-- This file is the schema of the lexemes that the lexer of the remastered front end
-- distinguishes. It states which lexeme kinds there are and which lexeme classes group
-- them, and no other file states either. `lexer.md`, beside this file, defines the terms
-- *lexeme kind*, *lexeme class*, *member* and *contain*, and `../front-end.md` defines the
-- term *text template*.
--
-- A text template that loads this file gets a table with two fields, from which it can
-- generate C++ declarations:
--
-- - `kinds` lists every lexeme kind, in the order in which this file defines the kinds.
--   Each entry has the fields `name` and `description`. A description is not empty, and
--   it consists of printable ASCII characters other than the quotation mark (`"`) and
--   the backslash, so a text template can write it between quotation marks as a string
--   literal of C++. It does not hold two question marks in a row either, because two
--   question marks and a third character can form a trigraph in such a literal.
-- - `classes` lists every lexeme class, in the order in which this file defines the
--   classes. Each entry has the fields `name`, `firstKind` and `kindCount`.
--
-- A name begins with an upper-case letter and consists of letters and digits, so it is an
-- identifier of C++, and no two entries of the two lists have the same name. The kinds
-- that a class contains are consecutive entries of `kinds`: `firstKind` is the first of
-- those entries, and `kindCount` is their number, which is at least 1.
--

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the lexer edits. It is a list
-- of definitions, and each definition is a table of one of two forms:
--
-- - A table with a field `kind` defines the lexeme kind of that name. Its field
--   `description` is the phrase by which a diagnostic names a lexeme of the kind: a noun
--   phrase in the singular, without an article, which is the specification's term for
--   such a lexeme where the specification defines one.
-- - A table with a field `class` defines the lexeme class of that name. Its other entries
--   are the definitions of the members of the class, each of which is a kind or another
--   class.
--
-- The definitions follow the lexical grammar of the specification, in
-- `spec/specification/lexical.md`, and they do not yet cover the whole of it. A class
-- stands for a nonterminal of that grammar whose alternatives the lexer distinguishes,
-- and each member of the class stands for one of those alternatives. A kind stands for a
-- nonterminal that matches whole lexemes, as opposed to parts of a lexeme, and whose
-- lexemes the lexer does not distinguish. `Whitespace` is a class with the members
-- `HorizontalSpace` and `LineBreak`, and `LineBreak` is a kind, although the grammar
-- gives it three alternatives, because no rule of the language treats one line break
-- differently from another. `LineComment` and `DocLineComment` are two kinds, although
-- their lexemes differ only in the number of slashes that they begin with, because a
-- documentation line comment is to document a declaration, by a rule not yet in the
-- specification. A kind or a class has the name of the nonterminal that it stands for. A
-- kind of the class `Punctuation` is the exception: the grammar gives each alternative of
-- `Punctuation` as a spelling and has no nonterminal for it, so the kind has a name that
-- describes the spelling, as `Underscore` does for `_`, and its description is the
-- spelling between single quotation marks. The definitions at the top level of the list
-- stand for alternatives of the nonterminal `Lexeme`, which has no class of its own
-- because that class would contain every kind.
--
-- The order of the definitions carries no meaning, at the top level of the list and among
-- the members of a class, so a new definition can go at any position in either.
--
local definitions = {
    { class = "Trivia",
        { class = "Whitespace",
            { kind = "HorizontalSpace", description = "horizontal whitespace" },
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
-- The table that this file returns gives the kinds as one list, and each class as a range
-- of that list. We get both from one walk over the definitions, in the order in which
-- this file gives them, and the walk checks each definition that it visits. The walk
-- appends each kind to `kinds` when it visits the definition of the kind. It visits the
-- definition of every member of a class before it visits the definition that follows the
-- class, so the kinds that it appends while it visits the members of a class are
-- consecutive, and they are exactly the kinds that the class contains.
--
local kinds = {}
local classes = {}

-- `visitClassDefinition` and `visitDefinition` call each other, so we declare
-- `visitDefinition` before the definition of `visitClassDefinition`, whose body refers
-- to it.
--
local visitDefinition

-- The names that the definitions visited so far give their kinds and their classes, as
-- the keys of a table.
--
local recordedNames = {}

-- Check the name that a definition gives its kind or its class, and record it in
-- `recordedNames`, so that each entry of `kinds` and of `classes` has a name of the form
-- that the comment at the head of this file states, and no two entries share a name.
--
local function checkAndRecordName(name)
    assert(
        type(name) == "string" and name:find("^%u%w*$"),
        "a definition of the lexeme schema has the name " .. tostring(name) ..
        ", which is not an upper-case letter followed by letters and digits")
    assert(not recordedNames[name], "two definitions of the lexeme schema have the name " .. name)
    recordedNames[name] = true
end

-- Visit the definition of a lexeme kind: check the definition, and append the kind to
-- `kinds`.
--
local function visitKindDefinition(definition)
    checkAndRecordName(definition.kind)

    -- A field `class`, or definitions inside the definition, belong to the definition of
    -- a class. The walk would leave that class and those definitions out of the lists
    -- that this file returns, without a message, so we reject such a definition.
    --
    assert(
        definition.class == nil,
        "the definition of the lexeme kind " .. definition.kind .. " has a field `class` as well")
    assert(
        #definition == 0,
        "the definition of the lexeme kind " .. definition.kind .. " has definitions inside it")

    -- Each entry of `kinds` has a description of the form that the comment at the head of
    -- this file states. We check the description here, where a message can name the kind.
    --
    local description = definition.description
    local function checkDescription(condition, problem)
        assert(
            condition,
            "the description of the lexeme kind " .. definition.kind .. " " .. problem)
    end
    checkDescription(type(description) == "string", "is missing, or is not a string")
    checkDescription(description ~= "", "is empty")
    checkDescription(not description:find('[^ -~]'), "has a character outside printable ASCII")
    checkDescription(not description:find('["\\]'), "has a quotation mark or a backslash")
    checkDescription(not description:find("??", 1, true), "has two question marks in a row")

    table.insert(kinds, { name = definition.kind, description = description })
end

-- Visit the definition of a lexeme class: check the definition, append the class to
-- `classes`, and visit the definitions of its members.
--
local function visitClassDefinition(definition)
    checkAndRecordName(definition.class)
    local class = { name = definition.class }
    table.insert(classes, class)

    -- The kinds that the class contains are the kinds that the walk appends to `kinds`
    -- while it visits the members, so we count the kinds before and after that visit.
    --
    local kindCountBeforeMembers = #kinds
    for _, memberDefinition in ipairs(definition) do
        visitDefinition(memberDefinition)
    end
    class.kindCount = #kinds - kindCountBeforeMembers

    -- Each entry of `classes` has a first kind, so `classes` cannot list a class that
    -- contains no kind. Such a class would also be one that no lexeme belongs to.
    --
    assert(class.kindCount > 0, "the lexeme class " .. class.name .. " contains no lexeme kind")
    class.firstKind = kinds[kindCountBeforeMembers + 1]
end

-- Visit a definition, by its form, and reject a definition that has neither form.
--
function visitDefinition(definition)
    if definition.kind then
        visitKindDefinition(definition)
    elseif definition.class then
        visitClassDefinition(definition)
    else
        error("a definition of the lexeme schema has neither a field `kind` nor a field `class`")
    end
end

for _, definition in ipairs(definitions) do
    visitDefinition(definition)
end

return {
    kinds = kinds,
    classes = classes,
}
