-- lexeme-defs.lua

--
-- # The Kinds and Classes of Lexeme
--
-- This file is the schema of the lexemes that the lexer of the remastered front end
-- distinguishes. It states which lexeme kinds there are and which lexeme classes group
-- them, and no other file states either. `lexer.md`, beside this file, defines the terms
-- *lexeme kind* and *lexeme class*.
--
-- The file returns a table with three fields, from which the templates of the lexer
-- generate C++ declarations:
--
-- - `kinds` lists every lexeme kind, in the order in which this file defines the kinds.
--   Each entry has the fields `name` and `description`, and the field `spelling` when
--   every lexeme of the kind has the same spelling.
-- - `classes` lists every lexeme class, in the order in which this file defines the
--   classes. Each entry has the fields `name`, `firstKind` and `kindCount`.
-- - `fixedSpellings` lists the lexeme kinds that are read by their spelling, as "The
--   Definitions" below describes. Each entry is an entry of `kinds`, and a kind with a
--   longer spelling comes before every kind with a shorter one.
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
-- - A table with a field `kind` defines the lexeme kind of that name. It has exactly one
--   of the fields `description` and `spelling`. `description` is the phrase by which a
--   message for a user names a lexeme of the kind. `spelling` is the spelling that every
--   lexeme of the kind has, and the description of such a kind is that spelling between
--   single quotation marks.
-- - A table with a field `class` defines the lexeme class of that name. Its other entries
--   are the definitions of the members of the class: the kinds that the class holds
--   directly, and the classes that are parts of it.
--
-- A kind that has a `spelling` is *read by its spelling*, unless its definition sets
-- `isReadBySpelling = false`. The lexeme at the start of a text is of a kind that is
-- read by its spelling when that spelling is the longest one, among the spellings of
-- all such kinds, that the text begins with. A definition sets the field to `false`
-- when that rule would be wrong for its kind: the spelling of `Underscore` also begins
-- the identifier `_x`, so the lexical grammar gives the rule for an underscore together
-- with the rule for identifiers.
--
-- The names and the nesting follow the lexical grammar of the specification, in
-- `spec/specification/lexical.md`. A kind or a class has the name of a nonterminal of that
-- grammar, and a class holds the nonterminals that are the alternatives of its own
-- nonterminal: `Whitespace` holds `HorizontalSpace` and `LineBreak` because the grammar
-- has the production `Whitespace => HorizontalSpace | LineBreak`.
--
-- The kinds of `Punctuation` and of `Operator` are the exception. The grammar gives each
-- of them as a spelling and has no nonterminal for it, so the kind has a name that
-- describes the spelling, as `Underscore` does for `_` and `PlusEquals` does for `+=`.
-- A name does not say what the lexeme means, because the meaning depends on where the
-- lexeme stands: `-` is the kind `Minus` whether it negates or subtracts.
--
-- `Invalid` is the other exception. It is the kind of a character that begins no lexeme
-- of the grammar, so the grammar has no nonterminal for it. We define it in the class
-- `Token`, because such a character stands where a token would stand.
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
            { kind = "OpenParenthesis", spelling = "(" },
            { kind = "CloseParenthesis", spelling = ")" },
            { kind = "OpenSquareBracket", spelling = "[" },
            { kind = "CloseSquareBracket", spelling = "]" },
            { kind = "OpenCurlyBrace", spelling = "{" },
            { kind = "CloseCurlyBrace", spelling = "}" },
            { kind = "Semicolon", spelling = ";" },
            { kind = "Colon", spelling = ":" },
            { kind = "Comma", spelling = "," },
            { kind = "Dot", spelling = "." },
            { kind = "Arrow", spelling = "->" },
            { kind = "DoubleArrow", spelling = "=>" },
            { kind = "At", spelling = "@" },
            { kind = "Equals", spelling = "=" },
            { kind = "QuestionMark", spelling = "?" },
            { kind = "Dollar", spelling = "$" },
            { kind = "DollarDollar", spelling = "$$" },
            { kind = "Underscore", spelling = "_", isReadBySpelling = false },
        },
        { class = "Operator",
            { kind = "Plus", spelling = "+" },
            { kind = "Minus", spelling = "-" },
            { kind = "Asterisk", spelling = "*" },
            { kind = "Slash", spelling = "/" },
            { kind = "Percent", spelling = "%" },
            { kind = "ExclamationMark", spelling = "!" },
            { kind = "Tilde", spelling = "~" },
            { kind = "Ampersand", spelling = "&" },
            { kind = "Pipe", spelling = "|" },
            { kind = "Caret", spelling = "^" },
            { kind = "LessThan", spelling = "<" },
            { kind = "GreaterThan", spelling = ">" },
            { kind = "LessThanEquals", spelling = "<=" },
            { kind = "GreaterThanEquals", spelling = ">=" },
            { kind = "EqualsEquals", spelling = "==" },
            { kind = "ExclamationMarkEquals", spelling = "!=" },
            { kind = "AmpersandAmpersand", spelling = "&&" },
            { kind = "PipePipe", spelling = "||" },
            { kind = "LessThanLessThan", spelling = "<<" },
            { kind = "GreaterThanGreaterThan", spelling = ">>" },
            { kind = "PlusPlus", spelling = "++" },
            { kind = "MinusMinus", spelling = "--" },
            { kind = "PlusEquals", spelling = "+=" },
            { kind = "MinusEquals", spelling = "-=" },
            { kind = "AsteriskEquals", spelling = "*=" },
            { kind = "SlashEquals", spelling = "/=" },
            { kind = "PercentEquals", spelling = "%=" },
            { kind = "AmpersandEquals", spelling = "&=" },
            { kind = "PipeEquals", spelling = "|=" },
            { kind = "CaretEquals", spelling = "^=" },
            { kind = "LessThanLessThanEquals", spelling = "<<=" },
            { kind = "GreaterThanGreaterThanEquals", spelling = ">>=" },
        },
        { kind = "Invalid", description = "invalid character" },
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

-- The walk also collects the kinds that are read by their spelling, in the order in
-- which this file defines them. `kindsBySpelling` maps the spelling of each of those
-- kinds to the kind.
local kindsReadBySpelling = {}
local kindsBySpelling = {}

-- `addClass` and `addDefinition` call each other, so we declare `addDefinition` before
-- the function that calls it first.
local addDefinition

-- Get the description of the lexeme kind that `definition` defines.
local function getDescription(definition)
    -- We check here that the definition has exactly one of the two fields that give a
    -- description, where the message can name the kind. Without the check, a kind that
    -- has neither field would stop the build with a message about a `nil` value, from
    -- the template that writes the descriptions.
    local hasDescription = definition.description ~= nil
    local hasSpelling = definition.spelling ~= nil
    assert(
        hasDescription ~= hasSpelling,
        "the lexeme kind " .. definition.kind .. " must have a description or a spelling, and not both")

    if hasSpelling then
        return "'" .. definition.spelling .. "'"
    end
    return definition.description
end

-- Is the lexeme kind that `definition` defines read by its spelling?
local function isReadBySpelling(definition)
    if definition.spelling == nil then
        return false
    end
    return definition.isReadBySpelling ~= false
end

-- Record that the lexeme kind `kind` is read by its spelling.
local function addKindReadBySpelling(kind)
    -- A text begins with a spelling of every length up to its own, so no text could
    -- tell a lexeme of an empty spelling from the lack of one.
    assert(#kind.spelling > 0, "the lexeme kind " .. kind.name .. " is read by an empty spelling")

    -- Two kinds that are read by the same spelling could not be told apart.
    local otherKind = kindsBySpelling[kind.spelling]
    if otherKind then
        error(
            "the lexeme kinds " .. otherKind.name .. " and " .. kind.name
            .. " are both read by the spelling " .. kind.spelling)
    end

    kindsBySpelling[kind.spelling] = kind
    table.insert(kindsReadBySpelling, kind)
end

-- Append the lexeme kind that `definition` defines to `kinds`.
local function addKind(definition)
    local kind = {
        name = definition.kind,
        description = getDescription(definition),
        spelling = definition.spelling,
    }
    table.insert(kinds, kind)

    if isReadBySpelling(definition) then
        addKindReadBySpelling(kind)
    end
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

--
-- ## Ordering the Fixed Spellings
--
-- `fixedSpellings` holds the kinds that are read by their spelling, with a longer
-- spelling before a shorter one. In that order, the first entry whose spelling a text
-- begins with is the entry with the longest such spelling.
--
-- We build the list one length at a time, from the longest spelling down. Kinds whose
-- spellings have the same length keep the order of their definitions. Their order among
-- themselves does not affect which entry a text finds first, because at most one of
-- several different spellings of one length begins a given text. Keeping the order of
-- the definitions makes the generated table the same in every build.
--
local fixedSpellings = {}

local longestSpellingLength = 0
for _, kind in ipairs(kindsReadBySpelling) do
    longestSpellingLength = math.max(longestSpellingLength, #kind.spelling)
end

for spellingLength = longestSpellingLength, 1, -1 do
    for _, kind in ipairs(kindsReadBySpelling) do
        if #kind.spelling == spellingLength then
            table.insert(fixedSpellings, kind)
        end
    end
end

return {
    kinds = kinds,
    classes = classes,
    fixedSpellings = fixedSpellings,
}
