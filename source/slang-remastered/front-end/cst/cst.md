# The Concrete Syntax Tree

The concrete syntax tree is the form in which the [remastered front end](../front-end.md) holds the syntactic structure of a source unit.
[The parser](../parser/parser.md) builds one tree for each source unit, from the token list that [the lexer](../lexer/lexer.md) made of it.
The chapter on syntactic structure in the specification, [`parsing.md`](../../../../spec/specification/parsing.md), defines the grammar that a tree follows, and this document describes how a tree represents a source unit, including one that does not fit the grammar.

## Concepts

The description of the tree uses the following terms:

- A _node_ stands for one construct of a source unit: a declaration, a statement, a term, or a part of one of those, such as a clause.
- A _node class_ says what construct a node stands for, as `IfStatement` and `NameTerm` do.
  A _concrete_ class is a class that a node can have.
  An _abstract_ class is a named set of classes, such as `Statement`, whose _members_ are classes, and no node has an abstract class as its class.
  A class is a member of at most one class, and every class but `Node` is a member of one.
  A class _contains_ a class that is a member of it, or of a class that it contains.
- A _field_ is a named part of a node, which holds tokens or other nodes.
  A class has the fields that its definition gives it, after the fields of the classes that contain it.
  A field is _optional_ when the grammar allows a construct to lack what the field holds.
- A node is _beneath_ the node whose field holds it, and beneath every node that this node is beneath in turn.
  The first of those is the node _above_ it.
- A _skipped token_ is a token of a source unit that no field of any node holds, and a _skipped range_ is a run of skipped tokens.
- The _tokens of a node_ are the tokens from its first token to its last token.
  Each of them is held by a field of the node or of a node beneath it, or is a skipped token.
  A node can have no tokens.
  Such a node is _empty_, and it stands before one token of the token list.

## The Shape of a Tree

The struct `SyntaxTree`, which `slang-remastered-syntax-tree.h` declares, holds what makes up a tree: a pointer to the token list that the tree was made from, the root, and the skipped ranges.
The root is a node of the class `SourceUnit`, and every other node is beneath it.

A tree is _concrete_ in that it accounts for every token of its source unit:

- **Coverage.**
  Each token of the token list is held by exactly one field of one node, or lies in exactly one skipped range.
  A field of the root holds the end-of-source-unit token.
- **Order.**
  The fields of a node, in the order of its class, hold tokens in the order of the token list.

A node holds a token as its index in the token list, and holds no trivia, because each token of the list holds its own.
A tree together with its token list therefore reproduces the text of the source unit, comments included, which is what a tool that rewrites source code needs.

A field has one of five kinds, which decides what it holds:

| Kind              | Holds                                                       |
| ----------------- | ----------------------------------------------------------- |
| `Token`           | One token                                                   |
| `Child`           | One node                                                    |
| `List`            | Any number of nodes                                         |
| `SeparatedList`   | Any number of nodes, with a separator token after each      |
| `SeparatedTokens` | One or more tokens, with a separator token between each two |

A separated list allows a separator after its last node, and it records for each node whether one is there.
The schema states the following for a field, and the section "The Schema of the Node Classes" describes the schema:

- For a field of the kind `Token`, the tokens that the field can hold: their lexeme kinds, and for a keyword their spellings.
- For a field of a kind that holds nodes, the class of the field.
  Each node of the field is a node of that class, or of a class that it contains, so the class of a field can be abstract.
- For a field of the kind `Token` or `Child`, whether the field is optional.
  An optional field holds `kNoToken` or null when the source has nothing for it.
  A field that is not optional holds a token or a node, except after a syntax error, as the next section describes.
- For a field of the kind `List` or `SeparatedList`, whether the grammar requires the list to hold at least one node.
- For a few classes, two optional fields that are alternatives.
  A node of such a class holds exactly one of the two, as a function declaration holds a body or a `;`.

Nodes are plain values in a memory arena, and nothing changes a node once the parser has finished it.
A tree is valid only while its arena and its token list both exist.

## Syntax Errors

The parser accepts every token list, so a tree has to represent a source unit that does not fit the grammar.
A syntax error leaves one or more of the following marks in a tree:

- **A field without its token.**
  A field of the kind `Token` that is not optional holds `kNoToken` when the source lacks the token.
- **A list without a separator or an item.**
  A separated list holds `kNoToken` for the separator between two nodes when the source lacks it.
  A field of the kind `SeparatedTokens` holds `kNoToken` for an item, or for a separator between two items, that the source lacks.
- **A missing node.**
  A field of the kind `Child` that is not optional, and whose class is concrete, holds a node with the flag `IsMissing` when the source lacks the whole construct.
  A missing node has the class of its field.
  It is empty, and each of its fields is empty: a field of the kind `Token` holds `kNoToken`, a field of the kind `Child` holds null, and a list holds nothing.
- **An error node.**
  Each of the abstract classes `Declaration`, `Statement`, `Term` and `BindingPattern` has a member whose name begins with `Error`, such as `ErrorStatement`.
  A node of such a class stands where the grammar requires a construct of the abstract class, and the tokens there begin no such construct.
  Its tokens, if it has any, are skipped tokens, apart from the modifiers of an erroneous declaration or statement, which the node holds.
- **A node of a concrete class around an absence.**
  A field that is not optional can have an abstract class without such a member, as the class `Condition`.
  Where the source lacks the construct of such a field, the parser builds a node of one member of the class, and that node has one of the other marks inside it, as an expression condition whose expression is an error term.
- **An empty list, or a node with neither of two alternatives.**
  A list that the grammar requires an entry of can be empty, and a node can hold neither of two fields that are alternatives.
- **A skipped range.**
  Tokens that fit nowhere are in a skipped range.
- **The flag `ContainsError` alone.**
  Some syntax errors leave nothing absent and skip nothing, such as two infix operators that need parentheses between them.
  The only mark of such an error is the flag of the nodes that it is in.

A node has the flag `ContainsError` when the parser found a syntax error in the node or in a node beneath it.
A node without the flag, and everything beneath it, therefore has the form that the grammar gives its class: no field that is not optional is empty, no list that the grammar requires an entry of is empty, the node holds exactly one of two alternative fields, and none of its tokens is skipped.
A later phase can thus work on the parts of a tree that have no syntax error, and it tests one flag to tell which those are.

A token that the lexer has reported is a skipped token wherever it stands.
Where such a token follows the last token of a node, it is no token of that node, and it does not give the node the flag.
The exception is a node that holds an empty node after such a token: the empty node stands before the next token, and the node that holds it reaches at least to the place where it stands.

`verifySyntaxTree`, which `slang-remastered-cst-verifier.h` declares, checks the properties of a tree that its documentation lists.
Those are the properties of this section and of the one before it that can be checked without parsing the tokens again.
The parser is written to build only trees that have them, and the tests run the verifier on every tree that they parse.

## The Schema of the Node Classes

`slang-remastered-cst-defs.lua` is the schema of the node classes, in the sense of [the fork's design principles](../../../../docs/remastered/README.md#design-principles): it is the one file that states which node classes there are, which classes are members of which, and which fields each class has.
`slang-remastered-cst-nodes.h` and `slang-remastered-cst-classes.cpp` hold [text templates](../front-end.md#generated-code) that load the schema, and the build generates the following from them:

- The enumerators of `CSTNodeClass`, one for each class
- A struct for each class, such as `CSTIfStatement`, with a data member for each field
- The table from which `getCSTClassInfo` returns the name, the description and the fields of a class
- `visitFields`, which passes each field of a node to a visitor, so that code such as the dump and the verifier can walk any tree without a case for each class

The schema lists the classes in an order in which each class is directly followed by the classes that it contains.
The build gives the classes consecutive values in that order, so the test of whether a node is of a class, `is`, is one comparison.

A change that adds a construct to the grammar does the following:

- It adds the production of the construct to the chapter on syntactic structure of the specification.
- It adds a definition to the schema.
- It writes the function of the parser that builds the new node.
- For a construct that begins with a keyword, it adds a syntax declaration to `../parser/slang-remastered-syntax-declaration-defs.lua`, and a case where the parser chooses a parsing function by the node class of a syntax declaration.

The dump and the verifier need no change.

## Tests and Tools

The unit tests of the tree are in `../../front-end-unit-test/unit-test-cst.cpp`, among [the unit tests of the front end](../../slang-remastered.md#unit-tests-of-the-front-end).

`dumpCSTNode`, which `slang-remastered-cst-dump.h` declares, renders a node and everything beneath it as text.
The tests of the parser state the trees that they expect in that form, and the dump tool shows the tree of a file in it:

```bash
./build/remastered/Release/bin/slang-remastered-dump -cst [-every-token] file.slang
```

## Decomposition and Ownership

Beside this document, the directory holds the following files:

- `slang-remastered-cst-defs.lua` is the schema of the node classes.
- `slang-remastered-cst-nodes.h` declares the node classes, the struct of each, and the types of the lists that a node holds.
- `slang-remastered-cst-classes.h` and `slang-remastered-cst-classes.cpp` hold the table of node classes and `visitFields`.
- `slang-remastered-syntax-tree.h` declares `SyntaxTree`, the functions that read the spelling of a token and the range of a token or of a node of a tree, the function that finds the first token of a declaration after its modifiers, and the functions that read an attribute by its name and by the literals of its arguments.
- `slang-remastered-cst-dump.h` and `slang-remastered-cst-dump.cpp` hold the dump.
- `slang-remastered-cst-verifier.h` and `slang-remastered-cst-verifier.cpp` hold the verifier.
