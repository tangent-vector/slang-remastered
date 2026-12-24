-- slang-remastered-syntax-declaration-defs.lua

--
-- # The Syntax Declarations
--
-- This file is the schema of the syntax declarations of the remastered front end. It
-- states which syntax classes there are, and which syntax declarations the language
-- has. No other source file of the compiler states either. The chapter on syntactic
-- structure of the specification, `spec/specification/parsing.md`, has a table of the
-- same syntax declarations, and a change to this file changes that table as well.
-- Nothing compares the two. `parser.md`, beside this file, defines the
-- terms *syntax declaration*, *syntax class*, *keyword* and *production*, and
-- `../front-end.md` defines the term *text template*.
--
-- The language reserves no word. A keyword is an identifier that the parser, at the
-- place where the identifier stands, finds to be the name of a syntax declaration of the
-- syntax class that the parser is looking for. One name can therefore have several
-- syntax declarations, each of a class of its own: `in` is a passing mode where a term
-- can begin, and begins an `in` clause after the pattern of a `for` statement.
--
-- A text template that loads this file gets a table with two keys:
--
-- - `classes` lists the syntax classes, in the order in which this file defines them.
--   Each entry has the key `name`, whose value begins with an upper-case letter and
--   consists of letters and digits.
-- - `declarations` lists the syntax declarations, in ascending order of their names by
--   the values of their bytes, and with the declarations of one name in the order of
--   their classes. Each entry has the keys `name`, `class` and `nodeClass`: the
--   identifier that is the keyword, the name of the syntax class, and the name of the
--   node class of the construct that the keyword begins. An entry also has the key
--   `classIndex`, which only the sort of this file uses.
--

local nodeSchema = require("source/slang-remastered/front-end/cst/slang-remastered-cst-defs.lua")

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the grammar edits. Each
-- definition gives a syntax class its name, and lists the syntax declarations of the
-- class. Each of those is a list of the name of a node class and the names of the
-- keywords that begin a construct of that class.
--
-- A syntax class stands for the nonterminal of the grammar at which the parser looks a
-- keyword up, and it has the name of that nonterminal. `SourceUnitHeader` is the one
-- class that stands for no single nonterminal: its keywords begin the declarations that
-- the grammar allows only at the head of a source unit.
--
-- A syntax declaration names its construct by a node class, because the parser makes a
-- node of that class for the construct that the keyword begins. The node class is an
-- abstract class where what follows the keyword decides the class of the node, as it
-- does for `for` and for `do`.
--
local definitions = {
    { class = "SourceUnitHeader",
        { "ModuleDeclaration", "module" },
        { "ImplementingDeclaration", "implementing" },
        { "IncludeDeclaration", "include" },
        { "ImportDeclaration", "import" },
    },
    { class = "Modifier",
        { "VisibilityModifier", "public", "internal" },
        { "FixityModifier", "prefix", "postfix" },
        { "StaticModifier", "static" },
    },
    { class = "DeclarationCore",
        { "FunctionDeclaration", "func" },
        { "EntryPointDeclaration", "entry_point" },
        { "ConstructorDeclaration", "init" },
        { "SubscriptDeclaration", "subscript" },
        { "PropertyDeclaration", "property" },
        { "VariableDeclaration", "let", "var" },
        { "ProgramParameterDeclaration", "param" },
        { "StructDeclaration", "struct" },
        { "EnumDeclaration", "enum" },
        { "EnumCaseDeclaration", "case" },
        { "InterfaceDeclaration", "interface" },
        { "ExtensionDeclaration", "extension" },
        { "TypeAliasDeclaration", "typealias" },
        { "AssociatedTypeDeclaration", "associatedtype" },
    },
    { class = "AccessorDeclaration",
        { "AccessorDeclaration", "get", "set", "ref" },
    },
    { class = "GenericParameter",
        { "GenericValueParameter", "let" },
        { "GenericPackParameter", "each" },
    },
    { class = "EffectClause",
        { "ThrowsClause", "throws" },
    },
    { class = "RequirementClause",
        { "WhereClause", "where" },
    },
    { class = "ElseClause",
        { "ElseClause", "else" },
    },
    { class = "InClause",
        { "InClause", "in" },
    },
    { class = "DoWhileClause",
        { "DoWhileClause", "while" },
    },
    { class = "CatchClause",
        { "CatchClause", "catch" },
    },
    { class = "StatementModifier",
        { "StaticModifier", "static" },
    },
    { class = "StatementCore",
        { "BindingStatement", "let", "var" },
        { "IfStatement", "if" },
        { "SwitchStatement", "switch" },
        { "CaseLabel", "case" },
        { "DefaultLabel", "default" },
        { "ForStatement", "for" },
        { "WhileStatement", "while" },
        { "DoStatement", "do" },
        { "ReturnStatement", "return" },
        { "BreakStatement", "break" },
        { "ContinueStatement", "continue" },
        { "DiscardStatement", "discard" },
        { "DeferStatement", "defer" },
    },
    { class = "Condition",
        { "OptionalBindingCondition", "let", "var" },
    },
    { class = "ForInitializer",
        { "BindingForInitializer", "let", "var" },
    },
    { class = "Term",
        { "ThrowTerm", "throw" },
        { "ExpandTerm", "expand" },
        { "PassingModeTerm", "in", "out", "inout", "ref", "borrow" },
    },
    { class = "PrefixTerm",
        { "TryTerm", "try" },
        { "EachTerm", "each" },
    },
    { class = "PrimaryTerm",
        { "KeywordTerm", "this", "true", "false", "none", "nullptr" },
    },
}

--
-- ## Listing the Classes and the Declarations
--

local nodeClassesByName = {}
for _, nodeClass in ipairs(nodeSchema.classes) do
    nodeClassesByName[nodeClass.name] = nodeClass
end

local classes = {}
local declarations = {}

for classIndex, definition in ipairs(definitions) do
    assert(type(definition.class) == "string" and definition.class:find("^%u%w*$"),
        "a syntax class has the name " .. tostring(definition.class) ..
        ", which is not an upper-case letter followed by letters and digits")
    table.insert(classes, { name = definition.class })

    -- No two syntax declarations of one class have the same name, because the class and
    -- the name are all that the parser has to choose a declaration by.
    --
    local namesOfClass = {}
    for _, entry in ipairs(definition) do
        local nodeClassName = entry[1]
        assert(nodeClassesByName[nodeClassName],
            "a syntax declaration of the class " .. definition.class .. " names " ..
            tostring(nodeClassName) .. ", which is not a node class")
        assert(#entry >= 2,
            "the node class " .. nodeClassName .. " of the syntax class " .. definition.class .. " has no keyword")
        for nameIndex = 2, #entry do
            local name = entry[nameIndex]
            assert(type(name) == "string" and name:find("^[%a_][%w_]*$"),
                "the syntax class " .. definition.class .. " has the keyword " .. tostring(name) ..
                ", which is not an identifier")
            assert(not namesOfClass[name],
                "the syntax class " .. definition.class .. " has two syntax declarations with the name " .. name)
            namesOfClass[name] = true
            table.insert(declarations, {
                name = name,
                class = definition.class,
                nodeClass = nodeClassName,
                classIndex = classIndex,
            })
        end
    end
end

-- Is the string `left` before the string `right` in the order of the values of their
-- bytes, in which a string comes after each of its proper prefixes?
--
-- The operator `<` of Lua orders strings by the current locale, which need not be this
-- order.
--
local function isBeforeInByteOrder(left, right)
    for index = 1, math.min(#left, #right) do
        local leftByte = left:byte(index)
        local rightByte = right:byte(index)
        if leftByte ~= rightByte then
            return leftByte < rightByte
        end
    end
    return #left < #right
end

-- The parser finds the syntax declarations of a name by a binary search that compares
-- the bytes of names, so the list is in that order. `table.sort` is not stable, so we
-- order the declarations of one name by their classes, which keeps the generated table
-- the same from one build to the next.
--
table.sort(declarations, function(left, right)
    if left.name ~= right.name then
        return isBeforeInByteOrder(left.name, right.name)
    end
    return left.classIndex < right.classIndex
end)

return { classes = classes, declarations = declarations }
