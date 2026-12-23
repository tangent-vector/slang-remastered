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
-- A text template that loads this file gets a table with three fields, from which it can
-- generate C++ declarations:
--
-- - `kinds` lists every lexeme kind, in the order in which this file defines the kinds.
--   Each entry has the fields `name` and `description`, and an entry for a kind with a
--   fixed spelling has the field `spelling` as well. A description or a spelling is not
--   empty, and it consists of printable ASCII characters other than the quotation mark
--   (`"`) and the backslash, so a text template can write it between quotation marks as a
--   string literal of C++.
-- - `classes` lists every lexeme class, in the order in which this file defines the
--   classes. Each entry has the fields `name`, `firstKind` and `kindCount`.
-- - `kindsScannedBySpelling` lists the entries of `kinds` for the kinds that the scanner
--   scans by their spelling, with every longer spelling before every shorter one.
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
-- - A table with a field `kind` defines the lexeme kind of that name. Its other fields
--   are described below.
-- - A table with a field `class` defines the lexeme class of that name. Its other entries
--   are the definitions of the members of the class, each of which is a kind or another
--   class.
--
-- The definition of a kind has the following fields besides `kind`:
--
-- - `spelling` is the *fixed spelling* of the kind: the one spelling that every lexeme of
--   the kind has. A kind whose lexemes differ in spelling, such as `Identifier`, has no
--   such field.
-- - `description` is the phrase by which a diagnostic names a lexeme of the kind: a noun
--   phrase in the singular, without an article, which is the specification's term for
--   such a lexeme where the specification defines one. A kind with a fixed spelling may
--   leave the description out, and its description is then the spelling between
--   apostrophes, such as `'+='`.
-- - `isScannedBySpelling = false` says that the scanner does not scan the kind by its
--   fixed spelling. The scanner scans every other kind with a fixed spelling by that
--   spelling: a text that begins with no lexeme of another form, such as a comment,
--   begins with a lexeme of such a kind when the spelling of the kind is the longest
--   among those spellings that the text begins with. Three kinds set the field. The spelling of `Underscore` also begins the identifier `_x`, so the scanner
--   scans an underscore together with identifiers. The spellings of `OpenAngleBracket`
--   and `CloseAngleBracket` are those of the operators `<` and `>`, and bracket matching
--   decides, after scanning, which of those operators are angle brackets.
--
-- The definitions follow the lexical grammar of the specification, in
-- `spec/specification/lexical.md`. A class stands for a nonterminal of that grammar whose
-- alternatives the lexer distinguishes, and each member of the class stands for one of
-- those alternatives. A kind stands for a nonterminal that matches whole lexemes, as
-- opposed to parts of a lexeme, and whose lexemes the lexer does not distinguish.
-- `Whitespace` is a class with the members `HorizontalSpace` and `LineBreak`, and
-- `LineBreak` is a kind, although the grammar gives it three alternatives, because no
-- rule of the language treats one line break differently from another. A kind or a class
-- has the name of the nonterminal that it stands for. The definitions at the top level of
-- the list stand for alternatives of the nonterminal `Lexeme`, which has no class of its
-- own because that class would contain every kind.
--
-- Two groups of definitions do not stand for a nonterminal of the grammar:
--
-- - The grammar gives each alternative of `Punctuation` and of `Operator` as a spelling,
--   so each of those kinds has a name that describes its spelling, as `PlusEquals` does
--   for `+=`. A name does not say what a lexeme means, because the meaning depends on
--   where the lexeme stands: `-` is the kind `Minus` whether it negates or subtracts.
-- - The classes `Bracket`, `OpeningBracket` and `ClosingBracket` group the punctuation
--   that bracket matching pairs up.
--
-- Two kinds stand for a nonterminal that no production of the grammar spells out,
-- because the prose of the chapter says what each matches:
--
-- - `DocumentText` is the kind of a run of the text of a document that is outside every
--   code block.
-- - `Invalid` is the kind of an *invalid token*: text in a code block that begins no
--   lexeme of the grammar. It is in the class `Token`, because an invalid token stands
--   where a token would stand.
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
            { kind = "BlockComment", description = "block comment" },
            { kind = "DocBlockComment", description = "documentation block comment" },
        },
        { kind = "DocumentText", description = "document text" },
    },
    { class = "Token",
        { kind = "Identifier", description = "identifier" },
        { class = "Literal",
            { class = "NumericLiteral",
                { kind = "IntegerLiteral", description = "integer literal" },
                { kind = "FloatingPointLiteral", description = "floating-point literal" },
            },
            { class = "TextLiteral",
                { kind = "StringLiteral", description = "string literal" },
                { kind = "CharacterLiteral", description = "character literal" },
            },
        },
        { class = "Punctuation",
            { class = "Bracket",
                { class = "OpeningBracket",
                    { kind = "OpenParenthesis", spelling = "(" },
                    { kind = "OpenSquareBracket", spelling = "[" },
                    { kind = "OpenCurlyBrace", spelling = "{" },
                    { kind = "OpenAngleBracket", spelling = "<", isScannedBySpelling = false },
                },
                { class = "ClosingBracket",
                    { kind = "CloseParenthesis", spelling = ")" },
                    { kind = "CloseSquareBracket", spelling = "]" },
                    { kind = "CloseCurlyBrace", spelling = "}" },
                    { kind = "CloseAngleBracket", spelling = ">", isScannedBySpelling = false },
                },
            },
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
            { kind = "Underscore", spelling = "_", isScannedBySpelling = false },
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
        { kind = "LanguageDirective", description = "language directive" },
        { kind = "EndOfSourceUnit", description = "end of source unit" },
        { kind = "Invalid", description = "invalid token" },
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

-- The entries of `kinds` for the kinds that the scanner scans by their spelling, and the
-- spellings of those kinds as the keys of a table.
--
local kindsScannedBySpelling = {}
local scannedSpellings = {}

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

    -- Each entry of `kinds` has a description, and a spelling if the kind has one, of the
    -- form that the comment at the head of this file states. We check both here, where a
    -- message can name the kind.
    --
    local function checkText(text, what)
        local function check(condition, problem)
            assert(condition, "the " .. what .. " of the lexeme kind " .. definition.kind .. " " .. problem)
        end
        check(type(text) == "string", "is missing, or is not a string")
        check(text ~= "", "is empty")
        check(not text:find('[^ -~]'), "has a character outside printable ASCII")
        check(not text:find('["\\]'), "has a quotation mark or a backslash")
    end

    -- A kind with a fixed spelling may leave its description out, and a diagnostic then
    -- names a lexeme of the kind by that spelling.
    --
    local spelling = definition.spelling
    local description = definition.description
    if spelling ~= nil then
        checkText(spelling, "spelling")
        description = description or ("'" .. spelling .. "'")
    end
    checkText(description, "description")

    local kind = { name = definition.kind, description = description, spelling = spelling }
    table.insert(kinds, kind)

    -- The scanner scans a kind by its fixed spelling unless the definition says otherwise.
    -- Two such kinds with one spelling would leave the scanner no way to choose.
    --
    assert(
        spelling ~= nil or definition.isScannedBySpelling == nil,
        "the lexeme kind " .. definition.kind .. " sets `isScannedBySpelling` and has no spelling")
    if spelling ~= nil and definition.isScannedBySpelling ~= false then
        assert(
            not scannedSpellings[spelling],
            "two lexeme kinds are scanned by the spelling " .. spelling)
        scannedSpellings[spelling] = true
        table.insert(kindsScannedBySpelling, kind)
    end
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

-- The scanner takes the first entry of `kindsScannedBySpelling` whose spelling a text
-- begins with, and the
-- lexeme is the longest such spelling, so every longer spelling has to come before every
-- shorter one. `table.sort` is not stable, so we order spellings of one length by their
-- characters, which keeps the generated table the same from one build to the next.
--
table.sort(kindsScannedBySpelling, function(left, right)
    if #left.spelling ~= #right.spelling then
        return #left.spelling > #right.spelling
    end
    return left.spelling < right.spelling
end)

return {
    kinds = kinds,
    classes = classes,
    kindsScannedBySpelling = kindsScannedBySpelling,
}
