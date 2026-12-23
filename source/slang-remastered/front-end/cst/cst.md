# The Concrete Syntax Tree

The concrete syntax tree is the form in which the [remastered front end](../front-end.md) holds the syntactic structure of a source unit.
[The parser](../parser/parser.md) builds one tree for each source unit, from the token list that [the lexer](../lexer/lexer.md) made of it.
The chapter on syntactic structure in the specification, [`parsing.md`](../../../../spec/specification/parsing.md), defines the grammar that a tree follows, and this document describes how a tree represents a source unit, including one that does not fit the grammar.

## Concepts

The description of the tree uses the following terms:

- A _node_ stands for one construct of a source unit: a declaration, a statement, a term, or a part of one of those, such as a clause.
- A _node class_ says what construct a node stands for, as `IfStatement` and `NameTerm` do.
  A _concrete_ class is the class of nodes, and corresponds to a production of the grammar.
  An _abstract_ class is a named set of classes, such as `Statement`, whose _members_ are classes.
  A class is a member of at most one class, and every class but `Node` is a member of one.
  A class _contains_ a class that is a member of it, or of a class that it contains.
- A _field_ is a named part of a node, which holds tokens or other nodes.
  A class has the fields that its definition gives it, after the fields of the classes that contain it.
  A field is _optional_ when the grammar allows a construct to lack what the field holds.
- The _tokens of a node_ are the tokens from its first token to its last token: the tokens that its fields and the nodes beneath it hold, and the tokens between them that the parser skipped.
- A _skipped range_ is a run of tokens of a source unit that no field of any node holds.

## The Shape of a Tree

`SyntaxTree`, which `slang-remastered-syntax-tree.h` declares, is a tree: the token list that it was made from, its root, and its skipped ranges.
The root is a node of the class `SourceUnit`, and every other node is beneath it.

A tree is _concrete_ in that it accounts for every token of its source unit:

- **Coverage.**
  Each token of the token list is held by exactly one field of one node, or lies in exactly one skipped range.
  The end-of-source-unit token is a field of the root.
- **Order.**
  The fields of a node, in the order of its class, hold tokens in the order of the token list.

A node holds a token as its index in the token list, and holds no trivia, because each token of the list holds its own.
A tree together with its token list therefore reproduces the text of the source unit, comments included, which is what a tool that rewrites source code needs.

A field has one of five kinds, which decides what it holds:

| Kind              | Holds                                                          |
| ----------------- | -------------------------------------------------------------- |
| `Token`           | One token                                                      |
| `Child`           | One node                                                       |
| `List`            | Any number of nodes                                            |
| `SeparatedList`   | Any number of nodes, with a separator token after each         |
| `SeparatedTokens` | One or more tokens, with a separator token between each two    |

A separated list allows a separator after its last node, and it records for each node whether one is there.
A field of the kind `Token` states which tokens it can hold: the lexeme kinds, and for a keyword the spellings.
A field of a kind that holds nodes states the class of those nodes, which can be abstract.

Nodes are plain values in a memory arena, and nothing changes a node once the parser has finished it.
A tree is valid for as long as its arena and its token list.

## Syntax Errors

The parser accepts every token list, so a tree has to represent a source unit that does not fit the grammar.
A syntax error leaves one of four marks in a tree:

- **A field without its token.**
  A field of the kind `Token` that is not optional holds `kNoToken` when the source lacks the token.
- **A missing node.**
  A field of the kind `Child` that is not optional, and whose class is concrete, holds a node with the flag `IsMissing` when the source lacks the whole construct.
  A missing node has no tokens, and each of its fields is empty.
- **An error node.**
  Each of the abstract classes `Declaration`, `Statement`, `Term` and `BindingPattern` has a member whose name begins with `Error`, such as `ErrorStatement`.
  A node of such a class stands where the grammar requires a construct of the abstract class and the tokens are none.
  Its tokens, if it has any, are skipped tokens, apart from the modifiers of an erroneous declaration or statement, which the node holds.
- **A skipped range.**
  Tokens that fit nowhere are in a skipped range.

A node has the flag `ContainsError` when the parser found a syntax error among its tokens, so a node without the flag, and everything beneath it, has the form that the grammar gives its class: no required field is empty, and none of its tokens is skipped.
A later phase can thus work on the sound parts of a tree with an error, and it tests one flag to tell which those are.

`verifySyntaxTree`, which `slang-remastered-cst-verifier.h` declares, checks that a tree has the properties of this section and of the one before it.
The parser is written to build only such trees, and the tests run the verifier on every tree that they parse.

## The Schema of the Node Classes

`slang-remastered-cst-defs.lua` is the schema of the node classes, in the sense of [the fork's design principles](../../../../docs/remastered/README.md#design-principles): it is the one file that states which node classes there are, which classes are members of which, and which fields each class has.
The headers and source files of this directory hold [text templates](../front-end.md#generated-code) that load the schema, and the build generates the following from them:

- The enumerators of `CSTNodeClass`, one for each class
- A struct for each class, such as `CSTIfStatement`, with a member for each field
- The table from which `getCSTClassInfo` returns the name, the description and the fields of a class
- `visitFields`, which passes each field of a node to a visitor, so that code such as the dump and the verifier can walk any tree without a case for each class

The schema lists the classes in an order in which the classes that a class contains directly follow it.
The build gives the classes consecutive values in that order, so the test of whether a node is of a class, `is`, is one comparison.

A change that adds a construct to the grammar adds a definition to the schema, and writes the function of the parser that builds the new node.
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
- `slang-remastered-syntax-tree.h` declares `SyntaxTree`.
- `slang-remastered-cst-dump.h` and `slang-remastered-cst-dump.cpp` hold the dump.
- `slang-remastered-cst-verifier.h` and `slang-remastered-cst-verifier.cpp` hold the verifier.
