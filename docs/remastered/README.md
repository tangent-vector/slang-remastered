# Slang Remastered

Slang Remastered is an experimental fork of [Slang](https://github.com/shader-slang/slang): of the shading language, of its compiler, and of its specification.
We use the fork to try out designs for the language, and for the front end of its compiler, that are costly to try out in a production compiler, which must keep existing code working.
To that end we are writing a new front end for the compiler, beside the front end that the fork inherited.

Three terms recur throughout this document:

- The _Slang project_ develops the Slang language, its compiler (in the repository [`shader-slang/slang`](https://github.com/shader-slang/slang)), and its specification (in the repository [`shader-slang/spec`](https://github.com/shader-slang/spec)).
- The _fork point_ is the release `v2026.24.2` of the Slang project's compiler, at which the fork's history leaves the Slang project's.
- The _maintainer_ is Theresa Foley (`tangent-vector` on GitHub), who decides the design of the fork, its rules, its language, and what its compiler includes.

The document has six parts:

- [What the Fork Is For](#what-the-fork-is-for) states the goals of the fork.
- [Non-Goals](#non-goals) states what the fork does not aim for.
- [The Design](#the-design) describes the compiler that we are building.
- [The Rules](#the-rules) states the rules, R1 to R14, that every change to the fork follows.
- [Features That Must Stay Possible](#features-that-must-stay-possible) lists the features that rule R9 protects.
- [Where Things Are](#where-things-are) says where the fork keeps its documents and its records.

The document describes a design and the rules for reaching that design, and it does not report progress.
The fork began as a copy of the Slang project's compiler at the fork point, to which we added a working draft of the Slang project's specification, and each change brings the repository closer to the design.
At a given commit, the repository can therefore lack a part of the design, and it can hold something that is no part of the design.
The history of the repository shows how far the work has come.

The design is not complete, and the document does not answer every question about the design or about the rules.
A question that the document leaves open is for the maintainer to decide.

## What the Fork Is For

[The Design](#the-design) defines the terms that the goals and the non-goals use, such as _front end_, _IR_, _serialized module_, and _new language_.
The fork has four goals, and the rules refer to a goal by the name that is in bold here:

1. **A proving ground.**
   The fork is a place to try out large redesigns of parts of the language, such as its type system, and of the front end of the compiler.
   The new front end is where we try them out: it does not have to accept existing Slang code, which keeps the cost of a trial low.
   We mean each trial of a design to end with a written verdict on the design, and with an estimate of what adopting the design would cost in the Slang project's compiler.
2. **A specified language.**
   The new front end accepts exactly the language that the specification in this repository defines.
3. **An adoptable front end.**
   The new front end emits IR that is built from the instructions and decorations that the Slang project's IR had at the fork point, so that it stays possible for the Slang project to adopt the code of the new front end into its own compiler.
4. **A written contract.**
   A back end assumes that the IR that it receives uses particular instructions and decorations in particular ways.
   Those assumptions are a contract between a front end and the back end, and we write the contract down in a document.
   A serialized module holds all the IR that a front end hands to the later steps, so the serialized modules are where a person or a tool can inspect whether that IR keeps to the written contract.

## Non-Goals

The following things are not goals of the fork:

- **Compatibility with HLSL or GLSL.**
  The new language is not designed to be compatible with either, in syntax or in semantics.
- **Compatibility with the Slang project's language, API, and serialized modules.**
  The fork is not designed to accept existing Slang code, to provide the public API of the Slang project's compiler, or to exchange serialized modules with that compiler.
- **Keeping up with the Slang project.**
  We do not merge the changes that the Slang project makes after the fork point.
- **A redesign of the IR.**
  We treat a redesign of the IR as a separate project.

Because these things are not goals, we promise none of them.
We also promise no compatibility between one commit of the fork and another.
The language that the new front end accepts can change from one commit to the next, and we promise nothing about reading a serialized module with any compiler other than the one that wrote it.

The compiler that we are building has fewer features and fewer targets than the Slang project's compiler.
We say that _the design leaves out_ a feature or a target when the compiler that we are building does not have it.
This document does not list what the design leaves out.
For a feature or a target that the inherited compiler had, the test manifest is the record, through the tests that we no longer run (see [The End of the Legacy Front End](#the-end-of-the-legacy-front-end)).

Each thing that the design leaves out reflects a decision about what the fork's compiler includes.
It says nothing about whether the Slang project's language or compiler will keep that feature or that target.
More generally, what we learn from the fork may inform the Slang project's design, and nothing that we try out in the fork commits the Slang project to anything.

## The Design

This section describes the compiler that we are building.
It uses the present tense for every part of that compiler, whether or not the repository holds the part yet.
It covers the parts of the design that the rules refer to, and [Features That Must Stay Possible](#features-that-must-stay-possible) states further parts, each as a provision for a feature.

### The Steps of Compilation

The compiler works in three steps:

- The _front end_ compiles the source code of one module to the Slang _IR_ (intermediate representation).
  It lexes and parses the source code, performs _semantic checking_ of the parsed module, lowers the checked module to IR, and runs the IR passes that apply to a single module, which include validation.
- _Composition_ assembles a program, computes the layout of a program for a target, and answers reflection queries.
- The _back end_ compiles a program to code for one target, using the layout that composition computed for that program and that target.
  It links the IR of the modules of the program, specializes and legalizes the linked IR, and emits code.

Four of the nouns in those descriptions have the following meanings:

- A _module_ is the unit of source code that a front end compiles at one time, and that other modules import.
- A _program_ is a set of compiled modules, together with a choice of entry points in those modules and a choice of specialization arguments.
  The user of the compiler's API makes those choices and names the modules to start from, and the program also includes the modules that those modules import, and the core module (see [Two Languages](#two-languages)).
  A program does not depend on a target.
- A _target_ is a kind of code that the back end can emit, such as SPIR-V.
  A target can have more than one output format, such as a binary form and a textual form.
- The _layout_ of a program for a target says where that target places each shader parameter of the program.

This document uses _front end_ in a narrower sense than the Slang project's design documents do.
In those documents, the front end also computes layout.

### Two Front Ends

The _new front end_ is the front end that we are writing from scratch.
Its lexer produces tokens, and its parser produces a concrete syntax tree, the _CST_.
Its checker, which is the part that performs semantic checking, produces a separate checked representation, the _HIR_ (high-level intermediate representation).
The new front end then lowers the HIR to IR.

The _legacy front end_ is the front end that the fork inherited.
It comprises the following inherited parts:

- The lexer and the preprocessor
- The parser
- The _AST_ (abstract syntax tree), which is the legacy front end's representation of a module
- The checker
- The lowering from the AST to IR
- The core module of the legacy language (see [Two Languages](#two-languages))

The IR passes that a front end runs on a single module belong to neither front end: both front ends run the same passes.

The source tree has a directory for most of the parts of the legacy front end, and a directory that is named for one part can hold code that does the work of another.
What a piece of code does decides which part it belongs to, and a case that stays in doubt goes to the maintainer.

The legacy front end stays in the repository while we build the new front end.
During that time it serves as an _oracle_: a reference implementation, with which we compare the new front end by running the same tests with both.
A difference between the two outcomes of a test is a question to settle, and it does not by itself show that the new front end is wrong.
The new front end can have a defect, the legacy front end can have a gap (R4), or the languages of the two front ends can differ by design on that source code (see [Two Languages](#two-languages)).

The build produces two compiler libraries, one for each front end.
Both compiler libraries contain the code for composition and the code of the back end.
R14 keeps it cheap to merge the two compiler libraries later into one library that holds both front ends, if we decide to.

### Two Languages

The two front ends accept two languages:

- The _legacy language_ is the language that the legacy front end accepts.
  It began as the language that the Slang project's compiler accepted at the fork point.
- The _new language_ is the language that we design in the fork.
  The specification defines it, and the new front end implements it.

A _construct_ is a syntactic form of a language, such as a kind of declaration or a kind of statement, together with its meaning.
The _common subset_ of the two languages is the source code that is valid in both languages and that means the same thing in both.
A test whose source code is in the common subset can run with both front ends, which is what lets the legacy front end serve as an oracle.

Each language has a _core module_ of its own, which is the module that declares the built-in types and functions of the language.
The core module of the new language is new, small, and written in the new language.

### The Specification

[`spec/`](../../spec) holds the specification.
Its starting text is a working draft of the Slang project's specification, which describes the Slang project's language and includes features that the new language does not have.
We turn that draft into the definition of the new language one feature at a time: a change that adds a feature to the new front end makes the passages of the specification about that feature state the feature as the maintainer has decided it, in the same change (R3).
A passage about a feature is _current_ once the new front end has the feature.
A passage that is not current is inherited draft, and it does not define the new language.

`spec/` does not mark which of its passages are current.
A reader who needs to know which passages are current has two sources of evidence: the new front end shows which features it implements, and the history of `spec/` shows which passages a change to the fork has written or revised.

Where the new front end and a current passage of the specification disagree, the specification is the definition, and the disagreement is a defect to correct.

### The End of the Legacy Front End

The _kept tests_ are the tests that we continue to run, and the test manifest says which tests those are (see [Where Things Are](#where-things-are)).
A test can stay in the repository without being a kept test: the tests of a feature that the design leaves out are an example.

We rewrite each kept test whose source code only the legacy front end accepts, so that the new front end accepts it.
When every kept test passes with the new front end, we delete the legacy front end, with one exception: the AST stays for as long as composition depends on it (see [Composition](#composition)).

### Composition

The code for composition is the code that the fork inherited, and it works on the AST.
This document does not describe how composition serves a program whose modules the new front end compiled, which have no AST.
What the other sections say about composition does not depend on the answer.

### The Reduced Back End

The back end is the back end that the fork inherited, reduced to two targets:

- _SPIR-V_, which the back end emits directly from IR, and not by way of code in a shading language such as GLSL
- _LLVM host_, which is _host code_ that the back end generates through LLVM

Host code is code that runs on a CPU as an ordinary executable or library does, as opposed to a shader.
Which of the inherited compiler's output formats each of the two targets includes is for the changes that reduce the back end to settle.

Along with the other targets, we remove features, tools, and parts of the public API.
The maintainer decides what we remove.

### Serialized Modules and the Seam

A _serialized module_ is the stored form of one compiled module.
It is the only thing that the front end hands to the later steps: composition and the back end never receive an object that a front end created in memory.
A serialized module holds three things:

- The _module interface_ describes the declarations and types that importing modules and composition need.
  It has a different form for each front end: the legacy front end writes its AST, and the new front end writes a description of the declarations that the module exports.
- The IR of the module is the result of the front end's lowering and of the IR passes that the front end runs.
- The source locations are precise enough that a diagnostic that the compiler emits from deserialized data is identical to the diagnostic that it would emit from the original data.

_The seam_ is the boundary between the front end and the later steps, which only serialized modules cross.
Work is on the _front-end side_ of the seam when the front end does it before the front end writes the serialized module.
Everything that composition and the back end do is on the other side of the seam.

### Ownership Scopes

An _ownership scope_ owns objects of a front end's representation of a module, together with the state that a checker keeps about those objects.
For the legacy front end those objects are AST objects, and for the new front end they are CST and HIR objects.
When an ownership scope ends, everything that it owns is destroyed.

Each compilation of a module by a front end has an ownership scope of its own, which owns every such object that the compilation creates or deserializes, and which lasts as long as the compilation.
Composition has ownership scopes that are distinct from the ownership scope of every compilation, and this document does not fix how many programs one ownership scope of composition serves, or how long it lasts.
The back end has no ownership scope, because it creates no AST, CST, or HIR object (R12).

IR objects are outside this definition: no ownership scope owns them, and R10 restricts them directly, in the same sentence as the objects that an ownership scope owns.

The word _scope_ on its own keeps its usual meaning in this repository, which is a scope of name lookup.

## The Rules

The following rules apply to every change to the fork.
Each rule has an identifier, so that a commit message or a review can cite it.
An identifier stays with its rule: a rule that is withdrawn keeps its identifier, and a new rule takes a new one.
Under the heading of each rule, the first paragraph states the rule, together with any list that the paragraph introduces, and the text after it explains the rule and settles particular cases.

A change reaches the fork as a pull request against the `main` branch of this repository, `tangent-vector/slang-remastered`.
Nobody opens a pull request for work on the fork against a repository of the Slang project.
`CLAUDE.md` and `AGENTS.md` say how the fork's process for changes departs from the Slang project's in other respects, and what they say holds for a human contributor as well as for a coding agent.
The guidance that the fork inherited, in those two files and elsewhere in the repository, still applies to a change, and it gives way wherever it conflicts with this document.

The code that a change adds or rewrites satisfies the rules.
The code that the fork inherited is older than the rules, and some of it does not satisfy them.
What becomes of such code depends on where it is:

- In the legacy front end, R7 allows a change for three purposes only.
  One of those purposes is to make the legacy front end satisfy R10, and none of them is to make it satisfy another rule, such as R2 or R8.
- Everywhere else, later changes bring the inherited code into line with the rules, or remove it.
  Until then, a change may leave such code as the change found it.

### R1: Compatible IR at the Seam

The IR that the new front end writes into a serialized module is a subset of the inherited IR, or it can be mechanically erased to one.
R1 constrains nothing else.
In particular, R1 asks for no compatibility with the Slang project in what composition and the back end do to IR.

The terms of the rule have the following meanings:

- The _inherited IR_ is the Slang project's IR as it was at the fork point.
- IR is a _subset of the inherited IR_ when it uses only instructions and decorations that the inherited IR defines, and uses them as the inherited back end assumes.
  The written contract records those assumptions.
- IR can be _mechanically erased_ to such a subset when it differs from one only by additions that a rewrite can remove, and when that rewrite needs nothing but the IR itself.
  The rule asks that such a rewrite be possible, and it does not ask that the repository contain one.

The rule serves the goal of [an adoptable front end](#what-the-fork-is-for).
The Slang project goes on changing its IR after the fork point, so the rule keeps that goal within reach, and it does not guarantee the goal.

### R2: Properties, Not Identity

The compiler describes each target by a description that has a name and that consists of named properties.
Common code may ask about the properties of a target, and it never asks which target the compiler is generating code for.
A check of the identity of a target appears only in target-specific code.

_Target-specific code_ is a part of the compiler that exists for exactly one target, such as the emitter for that target or the place where the properties of that target are set.
_Common code_ is all the other code of the compiler.
The following are examples of properties:

- Whether a resource, such as a texture, is an opaque handle or a pointer
- Whether the varying inputs and outputs of a shader are global variables or parameters
- Whether the addressing of the target is logical or physical

The rule keeps common code neutral among targets, which is what keeps it possible to add a target (see [Features That Must Stay Possible](#features-that-must-stay-possible)).

### R3: Specification Parity

The current passages of the specification and the new front end cover the same features.
A change that adds a feature to the new front end brings the specification of that feature up to date in the same change.
If we are not willing to specify a feature, the new front end does not implement it.

The rule serves the goal of [a specified language](#what-the-fork-is-for), and it is the reason that the specification is part of this repository.
[The Specification](#the-specification) says how the rule applies to the text that the fork inherited.

### R4: Common Subset

We keep the common subset of the legacy language and the new language large, and we write a test in the common subset wherever the test can be written there.
Outside the common subset, the new language may have constructs that the legacy language lacks, and it may lack constructs that the legacy language has.
Where a gap in the legacy front end keeps source code out of the common subset, a change may close the gap.

A _gap_ is a shortcoming of the legacy front end that keeps source code out of the common subset, and it is of one of two kinds: the legacy front end lacks a construct of the new language, or it has a defect in a construct that both languages have.
A construct that the new language deliberately lacks, or to which the new language deliberately gives another meaning, is not a gap.

We judge the size of the common subset by the share of the kept tests that run with both front ends.
The rule sets no threshold for that share, and a change that would reduce the share noticeably is a question for the maintainer.
When a change to the new language would take kept tests out of the common subset, for example by replacing a construct that those tests use, the usual remedy is to teach the legacy front end the new construct, which R7 allows.

### R5: One Front End per Program

One front end compiles every module of a program, including the core module.
The compiler never links IR from one front end with IR from the other.

Because the two front ends never contribute to the same program, they need not agree on mangled names.
A _mangled name_ is the name that a front end derives from a declaration, and by which the back end matches a reference in one module with a definition in another when it links IR.

The rule follows from the design: the module interface has a different form for each front end, and each language has a core module of its own, so a module that one front end compiled cannot import a module that the other compiled.

### R6: Shared Diagnostic IDs

The new front end reuses the diagnostic IDs of the legacy front end, wherever the legacy front end has a diagnostic for the same condition.
A test expects different diagnostics from the two front ends only as a last resort, and a test that does so states the reason in a comment.

A _diagnostic ID_ is the code that identifies a diagnostic, such as `E30015` for an undefined identifier.
The source code of the compiler calls that code a diagnostic ID, which is why this document does, and the Slang project's documentation for users calls it an error code.
The rule asks for the same diagnostic ID, and it does not ask for the same message text.
When the two front ends emit a diagnostic under the same diagnostic ID, a test that matches diagnostics by ID can state what it expects once, for both front ends.
A test that states the expected diagnostics once for each front end, for example under two FileCheck prefixes, expects the two front ends to differ, and the rule keeps such tests rare.

### R7: Minimal Change to the Legacy Front End

The legacy front end is an oracle, and it is not a codebase to improve.
A change alters the legacy front end only for one of the following purposes:

- To keep the code of the legacy front end building after a change removes something that the legacy front end used
- To widen the common subset, under R4
- To make the legacy front end satisfy R10

A change that has one of these purposes alters only as much of the legacy front end as the purpose requires.
The commonest case is a change that removes a feature from the rest of the compiler.
Such a change removes from the legacy front end only the code that no longer builds without the feature.

### R8: Generated Code

The definitions of tree nodes, of tokens, and of IR instructions are written in a schema, and a generator produces the C++ code for those definitions by filling in templates from the schema.
A change adds no tool that parses C++ source code in order to find definitions.

A _schema_ is a file, separate from the C++ code, that is the one authoritative statement of a set of definitions.
A _template_ is a text with placeholders, which the generator fills in.
The rule gives each definition a single source of truth, from which all the code for the definition derives.

The rule covers the nodes of the CST and of the HIR, the tokens of the new front end, and the instructions of the IR.
Two inherited arrangements are of the kind that the rule excludes, because each depends on the `slang-fiddle` tool, which parses the C++ declarations that are marked with the `FIDDLE()` macro:

- The nodes of the AST are defined by marked C++ declarations.
  R7 leaves that arrangement alone, so it stands for as long as the AST does.
- The instructions of the IR are listed in `source/slang/ir/slang-ir-insts.lua`, which has the form of a schema, and marked C++ declarations in `source/slang/ir/slang-ir-insts.h` and `source/slang/ir/slang-ir.h` supply part of their definitions.
  A later change makes the schema the one authoritative statement of those definitions.

A change that needs a new AST node or a new IR instruction while one of these arrangements stands follows the arrangement, as an exception to the rule.

### R9: Do Not Foreclose

Some features and targets that the design leaves out must stay possible to add.
[Features That Must Stay Possible](#features-that-must-stay-possible) lists them, each with the provisions that keep it possible, and the list treats a further target as a feature.
A change that would make one of those features impossible, or that would remove one of its provisions, needs an explicit decision from the maintainer, and the description of the change records that decision.

Most provisions are parts of the design, and a change that builds a part of the compiler builds the provisions that concern that part.
The other provisions keep tests in the repository, and they hold from the start.

### R10: Serialized Seam, Separate Ownership Scopes

Apart from diagnostics, the only output of the front end is a serialized module.
Each compilation of a module has its own ownership scope, and nothing from that ownership scope remains after the front end has written the serialized module.
Composition has its own ownership scopes, and it receives compiled modules only in serialized form.
No AST, CST, HIR, or IR object passes from one compilation to another, or between a compilation and composition, and neither does anything else that a compilation builds in memory, such as its tokens.

The rule applies to both front ends.
The new front end satisfies the rule from the start, and making the legacy front end satisfy the rule is one of the purposes for which R7 allows a change to the legacy front end.

The rule has three consequences that are easy to overlook:

- When a module imports another module, the front end reads the serialized module of the imported module, and never an AST or an HIR that is still in memory from an earlier compilation.
  When the imported module has no serialized module yet, the compiler first compiles the imported module, in an ownership scope of its own.
- The core module is not an exception.
  Each compilation loads what it needs of the core module from the serialized module of the core module, and so does composition.
- A cache may hold the bytes of serialized modules, and it never holds deserialized objects.

The rule serves the goal of [a written contract](#what-the-fork-is-for): because nothing but serialized modules leaves a front end, all the IR that a front end produces reaches the later steps through a serialized module, where it can be inspected against the written contract.
The rule also lets compilations of different modules run in parallel, and it lets the front end run in one process and the later steps in another.

A front end that reuses its state from one compilation to the next, as a language server might, would need an exception to the rule, which is the maintainer's to grant.

### R11: Diagnose Before Serializing

A change that adds a user-facing diagnostic about the code of a module puts the check that emits the diagnostic on the front-end side of the seam.
A _late check_ is a check that emits such a diagnostic and that runs on the other side of the seam.
A change adds a late check only when the check cannot go on the front-end side, for example because it needs linked or specialized IR.
Each late check is a debt.
A change that adds a late check also adds a comment at the check, and the comment records the reason that the front end could not perform the check.

We aim to bring the number of late checks toward zero, which is why the rule treats each one as a debt.
The late checks that the fork inherited are part of the same debt, and they carry no such comment.

Validation is on the front-end side of the seam when it finishes before the front end writes the serialized module, and that includes the validation passes that the front end runs on the IR of a module.

The rule does not apply to a diagnostic about an input to composition, such as a specialization argument that does not satisfy its constraint, because composition is the first step that sees that input.

The aim of the rule is that the compiler emits a diagnostic about the code of a module when it compiles that module, and not later, when it links a program that contains the module.

### R12: No Front-End Work After Composition

Of the representations of code that the earlier steps build, the back end uses only IR, with the source locations that IR carries, and layout.
It never calls a parser or a checker, and it never creates an AST, CST, or HIR object.
The rule does not constrain composition.

The rule keeps the work of a front end out of the back end, which is part of what lets two front ends use one back end.
A late check (R11) is not the work of a front end in this sense: it examines IR, and it calls no checker.

### R13: Grammar First

We write no parser code for a construct until the maintainer has accepted the grammar for that construct.
The rule applies to the parser of the new front end, and it applies to the parser of the legacy front end when a change teaches that parser a construct of the new language under R4.
The description of a change that adds parser code for a construct says that the maintainer has accepted the grammar for the construct.

The rule keeps decisions about syntax with the maintainer, who decides by reviewing a grammar, and not by reviewing parser code.
A proposal for new syntax, or for a change to grammar that the maintainer has accepted, goes to the maintainer before anyone writes parser code for it.
The maintainer keeps the grammar, and the record of what has been accepted, in a working document outside this repository, so a contributor who needs to know whether the grammar for a construct has been accepted asks the maintainer.
The grammar in the inherited draft of the specification does not count as accepted.
The accepted grammar for a construct enters the specification together with the implementation of the construct (R3).

### R14: Mergeable Compiler Libraries

The rule makes three requirements, which together keep it cheap to merge the two compiler libraries later into one library that holds both front ends:

- The new front end is its own build target, in its own C++ namespace, and the definition of that build target lists what the new front end may use from the rest of the source tree.
- New code, in any part of the source tree, keeps no process-wide mutable state.
- Code that both compiler libraries contain is compiled once and linked into both.

_Process-wide mutable state_ is data that the whole process shares and that code modifies while the process runs, such as a global variable that is not a constant.

We have not decided to merge the two compiler libraries, and the rule keeps the choice open.
One library would let a user of the compiler's API choose a front end without loading a different library.

Each requirement keeps a merge cheap in its own way:

- The first treats the new front end as a separate component of the compiler, and it keeps a record of what that component uses.
  While there are two compiler libraries, the library of the new front end leaves out the parser, the checker, and the lowering of the legacy front end, so the C++ linker rejects a use of them by the new front end.
  After a merge, only the list in the build target would keep the new front end from using them.
- The second keeps two front ends in one process from sharing state.
- The third keeps the two compiler libraries from differing in the code that both contain.

The first requirement also keeps the new front end separable from the rest of the compiler, which the goal of [an adoptable front end](#what-the-fork-is-for) needs.

## Features That Must Stay Possible

R9 protects the features that this section lists.
Some are features that the Slang project's compiler has, and others would be new.
The list makes no promise that we will add any of these features, or when, and the order of its items carries no meaning.

Each item names a feature, says what the feature is where the name does not, and then lists the provisions for the feature.
A _provision_ is something that keeps the feature possible: most provisions are parts of the design, and two keep tests in the repository.
The features are the following:

- **Non-copyable types.**
  `RayQuery` and `HitObject` are non-copyable types.
  - The checker of the new front end determines whether each expression denotes a value or a storage location.
  - The HIR states each access, each copy, and each move explicitly.
  - The tests of `RayQuery` and `HitObject` that we no longer run stay in the repository, as the suite that an implementation must pass, and the test manifest identifies them.
- **Lifetime validation.**
  Lifetime validation checks that code does not use a storage location after the lifetime of the storage location has ended.
  - The checker of the new front end determines whether each expression denotes a value or a storage location.
  - The HIR states each access, each copy, and each move explicitly.
- **Cooperative vectors and matrices.**
  These are types that only some targets provide.
  - The core module of the new language can declare, through its mechanism for intrinsics, a type that exists only where a property of the target holds.
- **Link-time specialization.**
  One module declares a type, a function, or a constant, and another module supplies the definition when a program is linked.
  - The module interface can describe a declaration whose definition another module supplies.
  - The back end matches a reference with a definition by mangled name when it links IR.
- **Automatic differentiation.**
  Differentiating a function yields another function, so the feature needs functions as values.
  - The type system of the new language has function types, and a function can take a function as an argument and return a function as its result.
  - The tests under `tests/autodiff` stay in the repository, as the suite that an implementation must pass.
- **`dyn` types.**
  Through a `dyn` type, code calls the methods of an interface by dynamic dispatch.
  - The kind system of the new language, which classifies what a type expression can denote, does not treat an interface as a proper type, which is a type that a value can have.
    The name of an interface alone is therefore never the type of a value, and `dyn` can be added without changing the meaning of existing code.
  - The IR keeps witness tables, which dynamic dispatch needs at run time.
- **Explicit layout modifiers.**
  `register` and `[vk::binding]` are examples.
  - The part of composition that computes layout takes explicitly assigned bindings as an input, which is empty while the feature is absent, and it assigns the remaining bindings around them.
- **A preprocessor.**
  - The lexer of the new front end hands tokens to the parser across an explicit boundary, at which a pass that maps tokens to tokens can be inserted.
  - A source location can describe a token that did not come directly from the text of a file.
- **A language server.**
  - The CST is lossless, which means that it preserves all of the source text.
  - The parser and the checker of the new front end produce a CST and an HIR for a module whose source code contains errors.
  - The HIR refers back to the CST.
- **Shader parameters that belong to an entry point or to a shader component.**
  A _shader component_ is a unit of shader code, other than a module or an entry point, that has shader parameters of its own, and neither language has such a unit.
  - The layout and the module interface both record, as data, what a shader parameter belongs to, so that a shader parameter can belong to something other than a module.
- **Rates in the type system.**
  A rate system lets a type say when a value is known and how often it is computed: when the code is compiled, for example, or once for each invocation of a shader.
  The new language first draws those distinctions as categories of variable declaration, such as a compile-time constant or a shader parameter.
  - The HIR node for a variable declaration records the category of the declaration, so that a rate system can replace the syntax for categories without changing how the checker of the new front end asks for the category of a declaration.
- **Operators with spellings that source code defines.**
  - The lexer of the new front end produces operator names as tokens, and the parser has no fixed list of operators built into it.
- **Mesh, tessellation, and geometry shader stages.**
  - The compiler holds the properties of each shader stage in a table, in which a further shader stage is a further entry.
  - The pass that legalizes varying parameters keeps the hooks through which it handles each shader stage, so that a further shader stage can supply its own.
- **More targets.**
  - Common code asks only about the properties of a target (R2).
- **Features that only host code uses, and a CPU target for kernels.**
  Classes and strings are examples of such features.
  A _kernel_ is an entry point that runs once for each element of a range, as a compute shader does.
  - The LLVM host target remains one of the targets of the compiler.
  - The properties of a target (R2) distinguish the execution of host code from the execution of a kernel.
- **Matrices as plain structures of row vectors.**
  The alternative, which the inherited IR has, is a matrix type that is built into the IR.
  - The new front end maps the matrix type of the core module to the matrix type of the IR in one place, so that a change of representation has one place to change.

## Where Things Are

The following table says where the fork keeps its own documents and records.
We can assign a path before its contents exist, so a path in the table can be absent from the repository at a given commit, as a part of the design can.

| Where                                | What the fork keeps there                                                                                              |
| ------------------------------------ | ---------------------------------------------------------------------------------------------------------------------- |
| `docs/remastered/README.md`          | This document                                                                                                          |
| `docs/remastered/tests.md`           | The explanation of the test manifest                                                                                   |
| `docs/remastered/metrics.md`         | The metrics by which we measure the compiler as the work proceeds, which that file defines                             |
| `docs/remastered/examples.md`        | The account of what we do with each example under `examples/`                                                          |
| Other files under `docs/remastered/` | The other documents of the fork, which include the verdicts on trials and the written contract that the goals describe |
| `tests/manifest.tsv`                 | The test manifest, which says what we do with each test                                                                |
| `spec/`                              | The specification, whose chapters are in `spec/specification/`                                                         |
| `CLAUDE.md` and `AGENTS.md`          | Guidance for coding agents, each with a section on working in the fork                                                 |
| `README.md`                          | The README that the fork inherited, below a notice about the fork                                                      |

The table assigns no path to the new front end.
The change that creates the new front end adds its path to the table.

We imported the starting text of `spec/` from commit `64d4027` on the `tfoley/jargon` branch of `shader-slang/spec`, which is a working branch and not the main branch of that repository.
The import also brought the Slang project's feature proposals, in `spec/proposals/`, which are inherited text like the rest of the draft.

Every other file of documentation or guidance in the repository, such as `CONTRIBUTING.md`, `.github/copilot-instructions.md`, and the files under `docs/` outside `docs/remastered/`, is text that the fork inherited.
That text describes the Slang project's language, compiler, and process, except where a change to the fork has revised it.
Three of those files, `.github/copilot-instructions.md`, `CONTRIBUTING.md`, and `REVIEW.md`, have at their head a paragraph that the fork wrote, which sends a reader to this document and to the section on working in the fork in `CLAUDE.md`.
