# Node Schemas

The remastered front end represents a program as trees of nodes, and [rule R8](../../../../docs/remastered/README.md#r8-generated-code) requires the definitions of the nodes to be written in a schema.
This directory provides the form in which such a schema is written, and the helper that reads a schema of that form for the [text templates](../front-end.md#generated-code) that generate C++ code from it.
The directory holds no schema yet.

## Concepts

A _node schema_ is a Lua file that defines the node classes of one kind of tree.

A _node class_ is a class of the nodes of a tree, which the generated C++ code represents as a C++ class.
A node class is either _abstract_ or _concrete_: every node is of exactly one concrete class, and an abstract class exists for other classes to derive from.
Each node class but one has a _parent_, which is the abstract class that it derives from directly.
The class without a parent is the _root_ of the schema, and every other class of the schema derives from it.

A _tag_ is the number that identifies a concrete class among the concrete classes of its schema.
The helper numbers the concrete classes from 0, in the order in which a depth-first walk of the tree of classes reaches them.
The _tag range_ of a class is the set of the tags of the concrete classes that are the class or derive from it.
Because of the order of the walk, the tags of a tag range are consecutive, so a test of whether a node is of a class compares the node's tag with the first tag of the range and with the number of its tags.

A _field_ is a named part of each node of a class.
A node of a class has the fields of each ancestor of the class and then the fields that the class adds.
The _kind_ of a field says what the field holds:

- A field of the kind `Child` refers to one node of a stated class.
- A field of the kind `ChildList` refers to a sequence of nodes of a stated class.
- A field of the kind `Value` holds a value of a C++ type that the schema names.

## Decomposition

`node-schema.lua` is the helper.
Its head comment shows the form of a schema, and the documentation of its function `defineNodeClasses` says what the helper computes: the classes in an order that puts each class before the classes that derive from it, the tag of each concrete class, the tag range of each class, and the fields of each class.
The helper rejects a schema that breaks a rule of the form, with an error that fails the build.

The test cases of the helper are in [`../../front-end-unit-test/unit-test-node-schema.lua`](../../front-end-unit-test/unit-test-node-schema.lua), and the unit test `nodeSchema` reports them.
