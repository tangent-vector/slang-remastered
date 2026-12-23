-- slang-remastered-cst-defs.lua

--
-- # The Node Classes of the Concrete Syntax Tree
--
-- This file is the schema of the concrete syntax tree of the remastered front end. It
-- states which node classes there are and which fields each class has, and no other file
-- states either. `cst.md`, beside this file, defines the terms *node*, *node class*,
-- *member*, *contain* and *field*, and `../front-end.md` defines the term *text template*.
--
-- A text template that loads this file gets a table with one field, `classes`, which
-- lists every node class. The list is in an order in which the classes that a class
-- contains directly follow that class, so that a class and the classes that it contains
-- are consecutive entries. An entry has the following fields:
--
-- - `name` is the name of the class, which begins with an upper-case letter and consists
--   of letters and digits.
-- - `parent` is the entry of the class that the class is a member of, or `nil` for the
--   one class that is a member of no class.
-- - `isAbstract` says whether the class has members. No node has an abstract class as
--   its class.
-- - `description` is the phrase by which a diagnostic names a node of the class. Only a
--   concrete class has one, and it consists of printable ASCII characters other than the
--   quotation mark and the backslash.
-- - `fields` lists the fields that the class adds to those of its parent, in the order
--   in which their tokens stand in the source. `allFields` lists the fields of the
--   parent, and of its parent in turn, before them.
-- - `containedClassCount` is the number of classes that the class contains, without the
--   class itself.
--
-- A field is a table with the following fields:
--
-- - `name` is the name of the field, which is an identifier of C++ that begins with a
--   lower-case letter.
-- - `kind` is `"Token"`, `"Child"`, `"List"`, `"SeparatedList"` or `"SeparatedTokens"`.
--   The functions of the section "The Kinds of Field" say what a field of each kind
--   holds.
-- - `isOptional` says, for a field of the kind `"Token"` or `"Child"`, whether a
--   well-formed node can lack the token or the child.
-- - `class` is the name of the class of the child, or of each child of the list.
-- - `tokens` lists the lexeme kinds and the lexeme classes of the tokens that a token
--   field, or the items of a field of the kind `"SeparatedTokens"`, can hold. Each entry
--   has the fields `name` and `isClass`.
-- - `keywords` lists the spellings that the identifier token of a token field can have,
--   for a token field that holds a keyword.
-- - `separator` is the name of the lexeme kind of the separators of a separated list.
-- - `hasOneSpelling` says whether every token that a token field can hold has the same
--   spelling, as a field for a piece of punctuation or for one keyword does.
-- - `declaringClass` is the name of the class whose definition gives the field.
--

local lexemeSchema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")

--
-- ## The Kinds of Field
--
-- The functions of this section write the fields of a class. A definition gives each
-- field as a list of its name and the result of one of these functions.
--

-- A field that holds a token of one of the lexeme kinds or lexeme classes that the
-- arguments name.
--
local function token(...)
    return { kind = "Token", tokenNames = { ... } }
end

-- A field that holds an identifier token that is a keyword with one of the spellings
-- that the arguments give.
--
-- The language reserves no word, so a keyword is an identifier that the parser found to
-- be bound to syntax at the place where the identifier stands.
--
local function keyword(...)
    return { kind = "Token", tokenNames = { "Identifier" }, keywords = { ... } }
end

-- A field that holds a child node of the class `className`.
--
local function child(className)
    return { kind = "Child", class = className }
end

-- The field `field`, changed so that a well-formed node can lack what it holds.
--
-- `field` is the result of `token`, of `keyword` or of `child`.
--
local function optional(field)
    field.isOptional = true
    return field
end

-- A field that holds a list of child nodes of the class `className`, with nothing
-- between them.
--
local function list(className)
    return { kind = "List", class = className }
end

-- A field that holds a list of child nodes of the class `className`, with a token of
-- the lexeme kind `separator` after each node but, optionally, the last.
--
local function separated(className, separator)
    return { kind = "SeparatedList", class = className, separator = separator }
end

-- A field that holds a list of tokens of the lexeme kind `tokenKind`, with a token of
-- the lexeme kind `separator` between each two of them.
--
local function separatedTokens(tokenKind, separator)
    return { kind = "SeparatedTokens", tokenNames = { tokenKind }, separator = separator }
end

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the grammar edits. Each
-- definition is a table with a field `class`, which is the name of the class:
--
-- - A definition with further definitions as its positional entries defines an abstract
--   class, and those entries define its members.
-- - Any other definition defines a concrete class, and has a `description`.
--
-- Either form can have `fields`. The fields of an abstract class are fields of every
-- class that it contains.
--
-- The classes follow the grammar of the specification, in `spec/specification/parsing.md`.
-- A nonterminal that only chooses among other nonterminals is an abstract class, and a
-- production with a structure of its own is a concrete class with the name of its
-- nonterminal. Where the grammar gives a nonterminal several alternatives with structure
-- and does not name them, this file names a class for each, such as `MemberTerm` and
-- `CallTerm` for two alternatives of `PostfixTerm`. The grammar's `Type` and `Expression`
-- are both `Term`, so they have no classes, and the name of a field says which of the two
-- the language expects there.
--
-- Four groups of classes stand for no nonterminal:
--
-- - `ErrorDeclaration`, `ErrorStatement`, `ErrorTerm` and `ErrorBindingPattern` stand
--   where the parser found no declaration, statement, term or binding pattern. They let
--   a field that requires a child always hold one.
-- - `SwitchLabelStatement` holds a `case` or `default` label that stands outside the
--   body of a `switch`, which the parser reports.
-- - `DoStatement` contains the two statements that begin with `do`, which the grammar
--   tells apart by the clause that follows their body.
-- - The grammar's `FunctionBody`, `EnumBody`, `FunctionTypeDomain` and `LambdaBody` each
--   choose between two forms that share no class. A class that has one of them holds an
--   optional field for each form, and a well-formed node holds exactly one of the two.
--
local definitions = {
    { class = "Node",

        { class = "SourceUnit", description = "source unit", fields = {
            { "languageDirective", optional(token("LanguageDirective")) },
            { "declarations", list("Declaration") },
            { "endOfSourceUnit", token("EndOfSourceUnit") },
        } },

        --
        -- Modifiers and attributes
        --

        { class = "Modifier",
            { class = "Attribute", description = "attribute", fields = {
                { "openBracket", token("OpenSquareBracket") },
                { "name", separatedTokens("Identifier", "Dot") },
                { "arguments", optional(child("AttributeArgumentsClause")) },
                { "closeBracket", token("CloseSquareBracket") },
            } },
            { class = "RateModifier", description = "rate modifier", fields = {
                { "atSign", token("At") },
                { "name", token("Identifier") },
            } },
            { class = "VisibilityModifier", description = "visibility modifier", fields = {
                { "keyword", keyword("public", "internal") },
            } },
            { class = "FixityModifier", description = "fixity modifier", fields = {
                { "keyword", keyword("prefix", "postfix") },
            } },
            { class = "StaticModifier", description = "'static' modifier", fields = {
                { "staticKeyword", keyword("static") },
            } },
        },

        --
        -- Declarations
        --

        { class = "Declaration", fields = {
                { "modifiers", list("Modifier") },
            },
            { class = "ModuleDeclaration", description = "module declaration", fields = {
                { "moduleKeyword", keyword("module") },
                { "name", token("Identifier") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ImplementingDeclaration", description = "'implementing' declaration", fields = {
                { "implementingKeyword", keyword("implementing") },
                { "module", child("ModuleReference") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "IncludeDeclaration", description = "include declaration", fields = {
                { "includeKeyword", keyword("include") },
                { "module", child("ModuleReference") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ImportDeclaration", description = "import declaration", fields = {
                { "importKeyword", keyword("import") },
                { "module", child("ModuleReference") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "FunctionDeclaration", description = "function declaration", fields = {
                { "funcKeyword", keyword("func") },
                { "name", token("Identifier", "Operator") },
                { "signature", child("FunctionSignature") },
                { "body", optional(child("BlockStatement")) },
                { "semicolon", optional(token("Semicolon")) },
            } },
            { class = "EntryPointDeclaration", description = "entry point declaration", fields = {
                { "entryPointKeyword", keyword("entry_point") },
                { "name", token("Identifier", "Operator") },
                { "signature", child("FunctionSignature") },
                { "body", optional(child("BlockStatement")) },
                { "semicolon", optional(token("Semicolon")) },
            } },
            { class = "ConstructorDeclaration", description = "constructor declaration", fields = {
                { "initKeyword", keyword("init") },
                { "signature", child("FunctionSignature") },
                { "body", optional(child("BlockStatement")) },
                { "semicolon", optional(token("Semicolon")) },
            } },
            { class = "SubscriptDeclaration", description = "subscript declaration", fields = {
                { "subscriptKeyword", keyword("subscript") },
                { "signature", child("FunctionSignature") },
                { "body", child("AccessorBody") },
            } },
            { class = "PropertyDeclaration", description = "property declaration", fields = {
                { "propertyKeyword", keyword("property") },
                { "name", token("Identifier") },
                { "typeAscription", child("TypeAscriptionClause") },
                { "body", child("AccessorBody") },
            } },
            { class = "AccessorDeclaration", description = "accessor declaration", fields = {
                { "accessorKeyword", keyword("get", "set", "ref") },
                { "parameters", optional(child("ParametersClause")) },
                { "body", optional(child("BlockStatement")) },
                { "semicolon", optional(token("Semicolon")) },
            } },
            { class = "VariableDeclaration", description = "variable declaration", fields = {
                { "variableKeyword", keyword("let", "var") },
                { "name", token("Identifier") },
                { "typeAscription", optional(child("TypeAscriptionClause")) },
                { "initialValue", optional(child("InitialValueClause")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ProgramParameterDeclaration", description = "program parameter declaration", fields = {
                { "paramKeyword", keyword("param") },
                { "name", token("Identifier") },
                { "typeAscription", optional(child("TypeAscriptionClause")) },
                { "initialValue", optional(child("InitialValueClause")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "StructDeclaration", description = "struct declaration", fields = {
                { "structKeyword", keyword("struct") },
                { "name", token("Identifier") },
                { "genericParameters", optional(child("GenericParametersClause")) },
                { "bases", optional(child("BasesClause")) },
                { "requirements", list("RequirementClause") },
                { "body", child("DeclarationBody") },
            } },
            { class = "InterfaceDeclaration", description = "interface declaration", fields = {
                { "interfaceKeyword", keyword("interface") },
                { "name", token("Identifier") },
                { "genericParameters", optional(child("GenericParametersClause")) },
                { "bases", optional(child("BasesClause")) },
                { "requirements", list("RequirementClause") },
                { "body", child("DeclarationBody") },
            } },
            { class = "EnumDeclaration", description = "enum declaration", fields = {
                { "enumKeyword", keyword("enum") },
                { "name", token("Identifier") },
                { "genericParameters", optional(child("GenericParametersClause")) },
                { "bases", optional(child("BasesClause")) },
                { "requirements", list("RequirementClause") },
                { "caseListBody", optional(child("EnumCaseListBody")) },
                { "declarationBody", optional(child("DeclarationBody")) },
            } },
            { class = "EnumCase", description = "enum case", fields = {
                { "name", token("Identifier") },
                { "initialValue", optional(child("InitialValueClause")) },
            } },
            { class = "EnumCaseDeclaration", description = "enum case declaration", fields = {
                { "caseKeyword", keyword("case") },
                { "name", token("Identifier") },
                { "initialValue", optional(child("InitialValueClause")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ExtensionDeclaration", description = "extension declaration", fields = {
                { "extensionKeyword", keyword("extension") },
                { "genericParameters", optional(child("GenericParametersClause")) },
                { "extendedType", child("Term") },
                { "bases", optional(child("BasesClause")) },
                { "requirements", list("RequirementClause") },
                { "body", child("DeclarationBody") },
            } },
            { class = "TypeAliasDeclaration", description = "type alias declaration", fields = {
                { "typealiasKeyword", keyword("typealias") },
                { "name", token("Identifier") },
                { "genericParameters", optional(child("GenericParametersClause")) },
                { "requirements", list("RequirementClause") },
                { "equals", token("Equals") },
                { "type", child("Term") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "AssociatedTypeDeclaration", description = "associated type declaration", fields = {
                { "associatedtypeKeyword", keyword("associatedtype") },
                { "name", token("Identifier") },
                { "bases", optional(child("BasesClause")) },
                { "requirements", list("RequirementClause") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ParameterDeclaration", description = "parameter declaration", fields = {
                { "externalLabel", optional(token("Identifier")) },
                { "name", token("Identifier") },
                { "typeAscription", child("TypeAscriptionClause") },
                { "defaultValue", optional(child("DefaultValueClause")) },
            } },
            { class = "ErrorDeclaration", description = "erroneous declaration" },
        },

        { class = "GenericParameter",
            { class = "GenericValueParameter", description = "generic value parameter", fields = {
                { "letKeyword", keyword("let") },
                { "name", token("Identifier") },
                { "typeAscription", child("TypeAscriptionClause") },
                { "defaultValue", optional(child("DefaultValueClause")) },
            } },
            { class = "GenericPackParameter", description = "generic pack parameter", fields = {
                { "eachKeyword", keyword("each") },
                { "name", token("Identifier") },
                { "typeAscription", optional(child("TypeAscriptionClause")) },
            } },
            { class = "GenericTypeParameter", description = "generic type parameter", fields = {
                { "name", token("Identifier") },
                { "typeAscription", optional(child("TypeAscriptionClause")) },
                { "defaultValue", optional(child("DefaultValueClause")) },
            } },
        },

        { class = "LambdaParameter", description = "lambda parameter", fields = {
            { "name", token("Identifier") },
            { "typeAscription", optional(child("TypeAscriptionClause")) },
        } },

        --
        -- The parts of declarations
        --

        { class = "ModuleReference",
            { class = "ModuleNameReference", description = "module name", fields = {
                { "name", separatedTokens("Identifier", "Dot") },
            } },
            { class = "ModulePathReference", description = "module path", fields = {
                { "path", token("StringLiteral") },
            } },
        },
        { class = "DeclarationBody", description = "declaration body", fields = {
            { "openBrace", token("OpenCurlyBrace") },
            { "declarations", list("Declaration") },
            { "closeBrace", token("CloseCurlyBrace") },
        } },
        { class = "AccessorBody", description = "accessor body", fields = {
            { "openBrace", token("OpenCurlyBrace") },
            { "accessors", list("AccessorDeclaration") },
            { "closeBrace", token("CloseCurlyBrace") },
        } },
        { class = "EnumCaseListBody", description = "list of enum cases", fields = {
            { "openBrace", token("OpenCurlyBrace") },
            { "cases", separated("EnumCase", "Comma") },
            { "closeBrace", token("CloseCurlyBrace") },
        } },
        { class = "FunctionSignature", description = "function signature", fields = {
            { "genericParameters", optional(child("GenericParametersClause")) },
            { "parameters", child("ParametersClause") },
            { "effects", list("EffectClause") },
            { "resultType", optional(child("ResultTypeClause")) },
            { "requirements", list("RequirementClause") },
        } },
        { class = "GenericParametersClause", description = "generic parameters clause", fields = {
            { "openAngleBracket", token("OpenAngleBracket") },
            { "parameters", separated("GenericParameter", "Comma") },
            { "closeAngleBracket", token("CloseAngleBracket") },
        } },
        { class = "ParametersClause", description = "parameters clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "parameters", separated("ParameterDeclaration", "Comma") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },
        { class = "TypeAscriptionClause", description = "type ascription clause", fields = {
            { "colon", token("Colon") },
            { "type", child("Term") },
        } },
        { class = "InitialValueClause", description = "initial value clause", fields = {
            { "equals", token("Equals") },
            { "value", child("Term") },
        } },
        { class = "DefaultValueClause", description = "default value clause", fields = {
            { "equals", token("Equals") },
            { "value", child("Term") },
        } },
        { class = "ResultTypeClause", description = "result type clause", fields = {
            { "arrow", token("Arrow") },
            { "type", child("Term") },
        } },
        { class = "BasesClause", description = "bases clause", fields = {
            { "colon", token("Colon") },
            { "bases", separated("Term", "Comma") },
        } },
        { class = "EffectClause",
            { class = "ThrowsClause", description = "'throws' clause", fields = {
                { "throwsKeyword", keyword("throws") },
                { "errorType", child("Term") },
            } },
        },
        { class = "RequirementClause",
            { class = "WhereClause", description = "'where' clause", fields = {
                { "whereKeyword", keyword("where") },
                { "proposition", child("Proposition") },
            } },
        },
        { class = "Proposition",
            { class = "ConformanceProposition", description = "conformance proposition", fields = {
                { "subject", child("Term") },
                { "colon", token("Colon") },
                { "type", child("Term") },
            } },
            { class = "ExpressionProposition", description = "expression proposition", fields = {
                { "expression", child("Term") },
            } },
        },

        --
        -- Arguments
        --

        { class = "CallArgumentsClause", description = "call arguments clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "arguments", separated("Argument", "Comma") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },
        { class = "SubscriptArgumentsClause", description = "subscript arguments clause", fields = {
            { "openBracket", token("OpenSquareBracket") },
            { "arguments", separated("Argument", "Comma") },
            { "closeBracket", token("CloseSquareBracket") },
        } },
        { class = "GenericArgumentsClause", description = "generic arguments clause", fields = {
            { "openAngleBracket", token("OpenAngleBracket") },
            { "arguments", separated("Argument", "Comma") },
            { "closeAngleBracket", token("CloseAngleBracket") },
        } },
        { class = "AttributeArgumentsClause", description = "attribute arguments clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "arguments", separated("Argument", "Comma") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },
        { class = "Argument",
            { class = "PositionalArgument", description = "positional argument", fields = {
                { "value", child("Term") },
            } },
        },

        --
        -- Terms
        --

        { class = "Term",
            { class = "LiteralTerm", description = "literal", fields = {
                { "literal", token("Literal") },
            } },
            { class = "NameTerm", description = "name", fields = {
                { "name", token("Identifier") },
                { "genericArguments", optional(child("GenericArgumentsClause")) },
            } },
            { class = "KeywordTerm", description = "keyword term", fields = {
                { "keyword", keyword("this", "true", "false", "none", "nullptr") },
            } },
            { class = "ParenthesizedTerm", description = "parenthesized term", fields = {
                { "openParenthesis", token("OpenParenthesis") },
                { "term", child("Term") },
                { "closeParenthesis", token("CloseParenthesis") },
            } },
            { class = "TupleTerm", description = "tuple", fields = {
                { "openParenthesis", token("OpenParenthesis") },
                { "elements", separated("Term", "Comma") },
                { "closeParenthesis", token("CloseParenthesis") },
            } },
            { class = "MemberTerm", description = "member access", fields = {
                { "base", child("Term") },
                { "dot", token("Dot") },
                { "name", token("Identifier") },
                { "genericArguments", optional(child("GenericArgumentsClause")) },
            } },
            { class = "CallTerm", description = "call", fields = {
                { "callee", child("Term") },
                { "arguments", child("CallArgumentsClause") },
            } },
            { class = "SubscriptTerm", description = "subscript", fields = {
                { "base", child("Term") },
                { "arguments", child("SubscriptArgumentsClause") },
            } },
            { class = "PostfixOperatorTerm", description = "postfix operator term", fields = {
                { "operand", child("Term") },
                { "operatorToken", token("Operator") },
            } },
            { class = "PrefixOperatorTerm", description = "prefix operator term", fields = {
                { "operatorToken", token("Operator") },
                { "operand", child("Term") },
            } },
            { class = "TryTerm", description = "'try' term", fields = {
                { "tryKeyword", keyword("try") },
                { "operand", child("Term") },
            } },
            { class = "EachTerm", description = "'each' term", fields = {
                { "eachKeyword", keyword("each") },
                { "operand", child("Term") },
            } },
            { class = "ThrowTerm", description = "'throw' term", fields = {
                { "throwKeyword", keyword("throw") },
                { "error", child("Term") },
            } },
            { class = "ExpandTerm", description = "'expand' term", fields = {
                { "expandKeyword", keyword("expand") },
                { "operand", child("Term") },
            } },
            { class = "PassingModeTerm", description = "term with a passing mode", fields = {
                { "passingMode", keyword("in", "out", "inout", "ref", "borrow") },
                { "type", child("Term") },
            } },
            { class = "InfixTerm", description = "infix operator term", fields = {
                { "left", child("Term") },
                { "operatorToken", token("Operator") },
                { "right", child("Term") },
            } },
            { class = "ConditionalTerm", description = "conditional term", fields = {
                { "condition", child("Term") },
                { "questionMark", token("QuestionMark") },
                { "thenTerm", child("Term") },
                { "colon", token("Colon") },
                { "elseTerm", child("Term") },
            } },
            { class = "FunctionTypeTerm", description = "function type", fields = {
                { "parameterTypes", optional(child("ParameterTypesClause")) },
                { "parameterType", optional(child("Term")) },
                { "effects", list("EffectClause") },
                { "arrow", token("Arrow") },
                { "resultType", child("Term") },
            } },
            { class = "LambdaTerm", description = "lambda", fields = {
                { "parameters", child("LambdaParametersClause") },
                { "doubleArrow", token("DoubleArrow") },
                { "expressionBody", optional(child("Term")) },
                { "blockBody", optional(child("BlockStatement")) },
            } },
            { class = "ErrorTerm", description = "erroneous term" },
        },
        { class = "ParameterTypesClause", description = "parameter types clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "types", separated("Term", "Comma") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },
        { class = "LambdaParametersClause", description = "lambda parameters clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "parameters", separated("LambdaParameter", "Comma") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },

        --
        -- Statements
        --

        { class = "Statement", fields = {
                { "modifiers", list("Modifier") },
            },
            { class = "BlockStatement", description = "block", fields = {
                { "openBrace", token("OpenCurlyBrace") },
                { "statements", list("Statement") },
                { "closeBrace", token("CloseCurlyBrace") },
            } },
            { class = "BindingStatement", description = "binding statement", fields = {
                { "binding", child("Binding") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "IfStatement", description = "'if' statement", fields = {
                { "ifKeyword", keyword("if") },
                { "condition", child("ConditionClause") },
                { "body", child("Statement") },
                { "elseClause", optional(child("ElseClause")) },
            } },
            { class = "SwitchStatement", description = "'switch' statement", fields = {
                { "switchKeyword", keyword("switch") },
                { "openParenthesis", token("OpenParenthesis") },
                { "subject", child("Term") },
                { "closeParenthesis", token("CloseParenthesis") },
                { "openBrace", token("OpenCurlyBrace") },
                { "cases", list("SwitchCase") },
                { "closeBrace", token("CloseCurlyBrace") },
            } },
            { class = "SwitchLabelStatement", description = "switch label outside a 'switch'", fields = {
                { "label", child("SwitchLabel") },
            } },
            { class = "ForStatement",
                { class = "CStyleForStatement", description = "'for' statement", fields = {
                    { "forKeyword", keyword("for") },
                    { "openParenthesis", token("OpenParenthesis") },
                    { "initializer", optional(child("ForInitializer")) },
                    { "firstSemicolon", token("Semicolon") },
                    { "condition", optional(child("Term")) },
                    { "secondSemicolon", token("Semicolon") },
                    { "step", optional(child("ForAction")) },
                    { "closeParenthesis", token("CloseParenthesis") },
                    { "body", child("Statement") },
                } },
                { class = "ForInStatement", description = "'for'-'in' statement", fields = {
                    { "forKeyword", keyword("for") },
                    { "openParenthesis", token("OpenParenthesis") },
                    { "pattern", child("BindingPattern") },
                    { "inClause", child("InClause") },
                    { "closeParenthesis", token("CloseParenthesis") },
                    { "body", child("Statement") },
                } },
            },
            { class = "WhileStatement", description = "'while' statement", fields = {
                { "whileKeyword", keyword("while") },
                { "condition", child("ConditionClause") },
                { "body", child("Statement") },
            } },
            { class = "DoStatement", fields = {
                    { "doKeyword", keyword("do") },
                    { "body", child("Statement") },
                },
                { class = "DoWhileStatement", description = "'do'-'while' statement", fields = {
                    { "whileClause", child("DoWhileClause") },
                } },
                { class = "DoCatchStatement", description = "'do'-'catch' statement", fields = {
                    { "catchClauses", list("CatchClause") },
                } },
            },
            { class = "ReturnStatement", description = "'return' statement", fields = {
                { "returnKeyword", keyword("return") },
                { "value", optional(child("Term")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "BreakStatement", description = "'break' statement", fields = {
                { "breakKeyword", keyword("break") },
                { "label", optional(token("Identifier")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ContinueStatement", description = "'continue' statement", fields = {
                { "continueKeyword", keyword("continue") },
                { "label", optional(token("Identifier")) },
                { "semicolon", token("Semicolon") },
            } },
            { class = "DiscardStatement", description = "'discard' statement", fields = {
                { "discardKeyword", keyword("discard") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "DeferStatement", description = "'defer' statement", fields = {
                { "deferKeyword", keyword("defer") },
                { "body", child("Statement") },
            } },
            { class = "LabeledStatement", description = "labeled statement", fields = {
                { "label", token("Identifier") },
                { "colon", token("Colon") },
                { "statement", child("Statement") },
            } },
            { class = "AssignmentStatement", description = "assignment statement", fields = {
                { "assignment", child("Assignment") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ExpressionStatement", description = "expression statement", fields = {
                { "expression", child("Term") },
                { "semicolon", token("Semicolon") },
            } },
            { class = "ErrorStatement", description = "erroneous statement" },
        },

        --
        -- The parts of statements
        --

        { class = "Binding", description = "binding", fields = {
            { "variableKeyword", keyword("let", "var") },
            { "pattern", child("BindingPattern") },
            { "initialValue", optional(child("InitialValueClause")) },
        } },
        { class = "Assignment", description = "assignment", fields = {
            { "target", child("Term") },
            { "equals", token("Equals") },
            { "value", child("Term") },
        } },
        { class = "BindingPattern",
            { class = "NameBindingPattern", description = "name binding pattern", fields = {
                { "name", token("Identifier", "Underscore") },
                { "typeAscription", optional(child("TypeAscriptionClause")) },
            } },
            { class = "TupleBindingPattern", description = "tuple binding pattern", fields = {
                { "openParenthesis", token("OpenParenthesis") },
                { "elements", separated("BindingPattern", "Comma") },
                { "closeParenthesis", token("CloseParenthesis") },
            } },
            { class = "ErrorBindingPattern", description = "erroneous binding pattern" },
        },
        { class = "MatchingPattern",
            { class = "WildcardMatchingPattern", description = "wildcard pattern", fields = {
                { "underscore", token("Underscore") },
            } },
            { class = "ExpressionMatchingPattern", description = "expression pattern", fields = {
                { "expression", child("Term") },
            } },
        },
        { class = "ConditionClause", description = "condition clause", fields = {
            { "openParenthesis", token("OpenParenthesis") },
            { "condition", child("Condition") },
            { "closeParenthesis", token("CloseParenthesis") },
        } },
        { class = "Condition",
            { class = "ExpressionCondition", description = "expression condition", fields = {
                { "expression", child("Term") },
            } },
            { class = "OptionalBindingCondition", description = "optional binding condition", fields = {
                { "binding", child("Binding") },
            } },
        },
        { class = "ElseClause", description = "'else' clause", fields = {
            { "elseKeyword", keyword("else") },
            { "body", child("Statement") },
        } },
        { class = "SwitchCase", description = "switch case", fields = {
            { "labels", list("SwitchLabel") },
            { "statements", list("Statement") },
        } },
        { class = "SwitchLabel",
            { class = "CaseLabel", description = "'case' label", fields = {
                { "caseKeyword", keyword("case") },
                { "pattern", child("MatchingPattern") },
                { "colon", token("Colon") },
            } },
            { class = "DefaultLabel", description = "'default' label", fields = {
                { "defaultKeyword", keyword("default") },
                { "colon", token("Colon") },
            } },
        },
        { class = "ForInitializer",
            { class = "BindingForInitializer", description = "binding of a 'for' statement", fields = {
                { "binding", child("Binding") },
            } },
            { class = "ForAction",
                { class = "AssignmentForAction", description = "assignment of a 'for' statement", fields = {
                    { "assignment", child("Assignment") },
                } },
                { class = "ExpressionForAction", description = "expression of a 'for' statement", fields = {
                    { "expression", child("Term") },
                } },
            },
        },
        { class = "InClause", description = "'in' clause", fields = {
            { "inKeyword", keyword("in") },
            { "sequence", child("Term") },
        } },
        { class = "DoWhileClause", description = "'while' clause of a 'do' statement", fields = {
            { "whileKeyword", keyword("while") },
            { "openParenthesis", token("OpenParenthesis") },
            { "condition", child("Term") },
            { "closeParenthesis", token("CloseParenthesis") },
            { "semicolon", token("Semicolon") },
        } },
        { class = "CatchClause", description = "'catch' clause", fields = {
            { "catchKeyword", keyword("catch") },
            { "parameters", optional(child("ParametersClause")) },
            { "body", child("Statement") },
        } },
    },
}

--
-- ## Listing the Classes
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from `definitions`, and checks each definition on the way.
--

-- The lexeme kinds and the lexeme classes of the lexeme schema, by name. A token field
-- names the kinds and the classes of the tokens that it can hold, and each name has to
-- be one of these.
--
local lexemeKindsByName = {}
for _, kind in ipairs(lexemeSchema.kinds) do
    lexemeKindsByName[kind.name] = kind
end
local lexemeClassesByName = {}
for _, class in ipairs(lexemeSchema.classes) do
    lexemeClassesByName[class.name] = class
end

-- Check the field `field` of the class with the name `className`, and give the field
-- the form that the comment at the head of this file describes.
--
local function finishField(field, className)
    local function check(condition, problem)
        assert(condition, "field `" .. className .. "." .. tostring(field.name) .. "` " .. problem)
    end
    check(type(field.name) == "string" and field.name:find("^%l%w*$"),
        "has a name that is not a lower-case letter followed by letters and digits")
    field.declaringClass = className

    -- A token field names lexeme kinds and lexeme classes. We record with each name
    -- whether it names a class, so that a text template can write the C++ expression
    -- for either.
    --
    if field.tokenNames then
        field.tokens = {}
        for _, tokenName in ipairs(field.tokenNames) do
            local isClass = lexemeClassesByName[tokenName] ~= nil
            check(isClass or lexemeKindsByName[tokenName] ~= nil,
                "names `" .. tokenName .. "`, which is neither a lexeme kind nor a lexeme class")
            table.insert(field.tokens, { name = tokenName, isClass = isClass })
        end
        field.tokenNames = nil
    end
    if field.separator then
        check(lexemeKindsByName[field.separator] ~= nil,
            "has the separator `" .. field.separator .. "`, which is not a lexeme kind")
    end
    for _, spelling in ipairs(field.keywords or {}) do
        check(spelling:find("^[%a_][%w_]*$"), "has the keyword `" .. spelling .. "`, which is not an identifier")
    end

    -- A keyword field has one spelling when it has one keyword. Any other token field
    -- has one spelling when it accepts one lexeme kind, and the lexemes of that kind all
    -- have the same spelling: the kind has a fixed spelling, or it is the end of a
    -- source unit, whose spelling is empty.
    --
    if field.kind == "Token" then
        if field.keywords then
            field.hasOneSpelling = #field.keywords == 1
        elseif #field.tokens == 1 and not field.tokens[1].isClass then
            local lexemeKind = lexemeKindsByName[field.tokens[1].name]
            field.hasOneSpelling = lexemeKind.spelling ~= nil or lexemeKind.name == "EndOfSourceUnit"
        end
    end
end

local classes = {}
local classesByName = {}

-- Add the class that `definition` defines, as a member of `parent`, and then the
-- classes that the positional entries of `definition` define.
--
-- The function adds a class before the classes that it contains, and adds those before
-- it returns, so a class and the classes that it contains are consecutive entries of
-- `classes`.
--
local function addClass(definition, parent)
    local class = {
        name = definition.class,
        parent = parent,
        isAbstract = #definition > 0,
        description = definition.description,
        fields = {},
        allFields = {},
    }
    assert(type(class.name) == "string" and class.name:find("^%u%w*$"),
        "a definition of the node schema has the name " .. tostring(class.name) ..
        ", which is not an upper-case letter followed by letters and digits")
    assert(classesByName[class.name] == nil, "two node classes have the name `" .. class.name .. "`")
    assert(class.isAbstract == (class.description == nil),
        "node class `" .. class.name .. "`: exactly the concrete classes have a description")
    assert(class.description == nil or not class.description:find('[^ -~]') and not class.description:find('["\\]'),
        "node class `" .. class.name .. "` has a description that a string literal cannot hold as it is")
    classesByName[class.name] = class

    if parent then
        for _, field in ipairs(parent.allFields) do
            table.insert(class.allFields, field)
        end
    end
    for _, entry in ipairs(definition.fields or {}) do
        local field = entry[2]
        field.name = entry[1]
        finishField(field, class.name)
        table.insert(class.fields, field)
        table.insert(class.allFields, field)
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

-- A field names the class of its children, which has to be a class of the schema. We
-- check the names once every class is known, because a field can name a class that a
-- later definition defines.
--
for _, class in ipairs(classes) do
    for _, field in ipairs(class.fields) do
        if field.class then
            assert(classesByName[field.class],
                "field `" .. class.name .. "." .. field.name .. "` names no node class")
        end
    end
end

return { classes = classes }
