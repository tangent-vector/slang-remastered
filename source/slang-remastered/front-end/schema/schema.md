# Node Schemas

The remastered front end is to build two kinds of tree from the source code of a module, the CST and the HIR, and [rule R8](../../../../docs/remastered/README.md#r8-generated-code) requires the definitions of their nodes to be written in a schema.
This directory provides the form in which such a schema is written, and the Lua function `defineNodeClasses`, which computes from a schema of that form what the [text templates](../front-end.md#generated-code) that generate C++ code from the schema need.
The directory holds no node schema yet, and no text template generates code from one, so this document describes the generated code as what it is to be.
The schema of the lexemes has another form, and it is in [`../lexer/`](../lexer/lexer.md).

## Concepts

A _node schema_ is a schema, in the sense of rule R8, for the node classes of one kind of tree: a Lua file that is the one statement of those classes.
The file makes one call of `defineNodeClasses`, which holds the definitions of the classes, and returns the result of the call.
The _prefix_ of a schema is an identifier, such as `CST`, that the generated C++ code is to put before the name of each class of the schema.
A message about a mistake in a schema names the schema by its prefix, unless the mistake is in the prefix.

A _node class_ is a category of the nodes of a tree, which the generated C++ code is to represent as a C++ class.
The definition of a node class gives the class a name, gives the class a parent unless the class is the root, can give the class a description, and says whether the class is abstract or concrete.
A definition cannot say yet what a node of the class holds: the form has no way to define the fields of a class.

A node class is either _abstract_ or _concrete_.
Every node belongs to exactly one concrete class, which is the concrete class of the node, and an abstract class exists for other classes to derive from.
Each node class but one has a _parent_, which is an abstract class.
A class _derives from_ its parent, and from every class that its parent derives from.
The class without a parent is the _root_ of the schema, and every other class of the schema derives from it.
A node _is of_ a class when the concrete class of the node is that class or derives from it.
The _class hierarchy_ of a schema is the classes of the schema with what `defineNodeClasses` computes for them, as the function returns them.

A _tag_ is the number that identifies a concrete class among the concrete classes of its schema.
`defineNodeClasses` numbers the concrete classes from 0, in the order in which a depth-first walk of the tree of classes reaches them.
The walk visits the classes that have the same parent in the order of their definitions, so the order of the definitions in a schema decides the tags.
The _tag range_ of a class is the set of the tags of the concrete classes that are the class or derive from it.
Because of the order of the walk, the tags of a tag range are consecutive, so a test of whether a node is of a class is one test of whether the tag of the node is in a range of consecutive numbers.

## Decomposition

`slang-remastered-node-schema.lua` holds `defineNodeClasses`.
The head comment of the file shows the form of a schema and lists the rules that a schema keeps.
The documentation of `defineNodeClasses` says what the function returns: the classes in an order that puts each class before the classes that derive from it, the tag of each concrete class, and the tag range of each class.
The function rejects a schema that breaks a rule, with an error that fails the build.

The test cases of `defineNodeClasses` are in [`../../front-end-unit-test/unit-test-node-schema.lua`](../../front-end-unit-test/unit-test-node-schema.lua), and the unit test `nodeSchema` reports them.
