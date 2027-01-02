// slang-remastered-lowering.cpp
#include "slang-remastered/lowering/slang-remastered-lowering.h"

#include "slang-remastered/front-end/checker/slang-remastered-checker.h"
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"
#include "slang/ir/slang-ir-insts.h"

//
// # Lowering a Checked Module to IR
//
// This file implements `lowerModule`, which turns the HIR of a checked module into IR.
// `lowering.md`, beside this file, says what each declaration and each body node
// becomes, and defines the term *code context*.
//
// The HIR and the IR differ in five ways that shape the work:
//
// - The HIR refers to a declaration by its binding, wherever the source text declares
//   it, and an instruction of the IR can only refer to an instruction that exists. We
//   therefore create the instruction of a declaration when something first needs it,
//   and keep a table from each binding to its instruction. The body of a function is
//   lowered later, from a queue, so that a function that calls itself, or a function
//   that the source text declares later, already has an instruction to call.
// - A body node that denotes a place has no single form in the IR. A place that
//   lowering gives storage has an address, which a `load` reads and a `store` writes,
//   and any other place is just the value that it was given. `lowerPlace` returns which
//   of the two a place is, and the code that lowers a node that uses a place handles
//   both.
// - A statement of the HIR is a tree, and the IR is a list of blocks, each of which
//   ends in a terminator: a jump, a branch or a return. Each statement adds
//   instructions to the block that the builder of the code context points at, and a
//   statement that jumps or branches starts new blocks.
// - A generic declaration of the HIR holds its members, and a generic of the IR holds
//   the instructions of one value. Each declaration that is generic, or that lies in a
//   generic declaration, therefore gets generics of its own: one for each generic
//   declaration that the declaration is or lies in, with an IR parameter for each
//   generic parameter of that declaration. One generic parameter then has a separate IR
//   parameter in each declaration that can name it. The functions that lower a type
//   therefore take a *generic environment*: the table that says which instruction
//   stands for each generic parameter that the code at hand can name. A reference with
//   generic arguments becomes a `specialize` instruction of the generic at the
//   instructions of the arguments: the IR type of each type argument, and the witness
//   of each constraint.
// - An interface of the HIR holds its requirements, a conformance is a member of its
//   stating declaration, and a term reaches a requirement through a witness. In the IR,
//   a requirement is a key. An interface type gives each key what a conforming type has
//   to provide for it: the type of a function, an `associated_type` instruction for an
//   associated type, or a witness table type for a conformance requirement. A
//   conformance is a witness table that gives each key what the nominal type provides:
//   a function, a type or a witness. A use of a requirement through a witness looks the
//   key up in a witness table. An interface, the types of its requirements and the
//   conformances to it can each mention the others. We therefore create each of them
//   when something first needs it, and record the instruction that a use of a
//   declaration refers to before we lower a type for the declaration, apart from the
//   witness table of a conformance without generics.
//
// The functions of module scope of the core module have no body, because each stands
// for an operation that the IR has an instruction for. A call of one applies that
// instruction to the values of its arguments, after it has made a vector of an operand
// that works with each element of the other operand. A call of a compound assignment,
// such as `+=`, of an increment or of a decrement also reads the place of its first
// operand before the instruction, and writes the result there after it. The
// constructors of the scalar core types have no body either, and a call of one is a
// cast. The functions of the byte address buffer types have no body either, and a call
// of one is the instruction that loads a value from the buffer or stores one to it.
//

namespace SlangRemastered
{

namespace
{

using Slang::IRBlock;
using Slang::IRBuilder;
using Slang::IRBuilderSourceLocRAII;
using Slang::IRFunc;
using Slang::IRGeneric;
using Slang::IRGlobalValueWithCode;
using Slang::IRInst;
using Slang::IRModule;
using Slang::IROp;
using Slang::IRType;

/// What an expression that denotes a place lowers to.
///
struct LoweredPlace
{
    /// The address of the place when `isAddress` is `true`, and otherwise the value
    /// that the place holds.
    ///
    IRInst* inst = nullptr;

    /// Is `inst` the address of the place, and not the value that the place holds?
    /// `lowering.md` lists the places that have an address.
    ///
    bool isAddress = false;
};

/// A *generic environment* says which instruction of the IR stands for each generic
/// parameter that the code at hand can name. The instruction is the IR parameter of a
/// generic, for code inside that generic. It is the instruction of a generic
/// argument where we lower something at the generic arguments of a reference: the
/// default value of a parameter where a call passes it, and the proposition of a
/// conformance where a reference states the conformance as a witness. The instruction
/// of a type parameter is an IR type, and that of a witness parameter is a witness.
///
/// For the type of a requirement of an interface, and for the default value of a
/// parameter of one, the generic environment also gives the instructions that stand
/// for the conforming type and for the self witness parameter of the interface.
///
using GenericEnvironment = Dictionary<const DeclBinding*, IRInst*>;

/// The IR generics that hold the instructions of one declaration: one for each generic
/// declaration that the declaration is or lies in.
///
struct GenericsOfDeclaration
{
    /// The builder that adds an instruction to the innermost generic, or to the module
    /// when the declaration has no generics.
    ///
    IRBuilder builder;

    /// The generic content that each generic stands for, from the outermost inward.
    ///
    List<const DeclContent*> contents;

    /// The generics, in the order of `contents`.
    ///
    List<IRGeneric*> irGenerics;

    /// The generic environment of the instructions inside the innermost generic: the
    /// IR parameter of each generic parameter of `contents`.
    ///
    GenericEnvironment environment;
};

/// A callable whose body waits to be lowered.
///
struct QueuedCallable
{
    /// The binding of the callable.
    ///
    const DeclBinding* binding = nullptr;

    /// The IR function of the callable, which gets the blocks of the body.
    ///
    IRFunc* func = nullptr;

    /// The generic environment of the body: the IR parameter of each generic parameter
    /// that the body can name.
    ///
    GenericEnvironment genericEnvironment;
};

/// The blocks that the jumps of one loop, or of one `Switch`, go to.
///
struct BlocksOfJumps
{
    /// The block that a `break` jumps to: the block after the statement.
    ///
    IRBlock* breakBlock = nullptr;

    /// The block that a `continue` jumps to: the block that a loop goes to when the
    /// statement that it repeats ends. It is null for a `Switch`, which no `continue`
    /// names.
    ///
    IRBlock* continueBlock = nullptr;
};

/// The block in which the statement of one `CatchClause` begins, with the type of the
/// thrown errors that the clause takes.
///
struct BlockOfCatchClause
{
    /// The type of the thrown errors that the clause takes, or null when the clause
    /// takes the thrown errors of every type.
    ///
    const Value* typeOfThrownErrors = nullptr;

    /// The block in which the statement of the clause begins. It takes the thrown
    /// error as its parameter when `typeOfThrownErrors` is not null, and has no
    /// parameter otherwise.
    ///
    IRBlock* block = nullptr;
};

/// A code context: what lowering knows about the code that it is building, which is the
/// body of one function or the initial value of one variable.
///
struct CodeContext
{
    /// The builder that adds each instruction of the code after the instructions that
    /// the code has so far.
    ///
    IRBuilder builder;

    /// The IR function or the IR global variable that holds the blocks of the code. It
    /// is null for the value of a constant, whose instructions stand where no code
    /// runs: in the module itself, or in the block of an IR generic for a constant that
    /// lies in a generic declaration.
    ///
    IRGlobalValueWithCode* owner = nullptr;

    /// The syntax tree that the body nodes of the code came from.
    ///
    const SyntaxTree* tree = nullptr;

    /// The generic environment of the code.
    ///
    GenericEnvironment genericEnvironment;

    /// The place of the instance that `this` denotes. Its instruction is null when the
    /// code has no instance.
    ///
    LoweredPlace instance;

    /// Is the code the body of a constructor, which returns the instance when it ends?
    ///
    bool isBodyOfConstructor = false;

    /// The place of each parameter and of each local variable that the code has
    /// declared so far.
    ///
    Dictionary<const DeclBinding*, LoweredPlace> variables;

    /// The blocks of the jumps of each loop and of each `Switch` that lowering has met
    /// in the code so far.
    ///
    Dictionary<const BodyNode*, BlocksOfJumps> blocksOfJumps;

    /// The block at the end of the innermost scope around the statement that lowering
    /// is at: the block in which control goes on when it reaches the end of that scope.
    /// It is null in the scope of a `BlockStmt` until a `Defer` of that scope asks for
    /// the block, because only a `Defer` needs it.
    ///
    IRBlock* endBlockOfScope = nullptr;

    /// The number of `Defer` statements that are pending at the statement that
    /// lowering is at: those that stand before it in a scope around it.
    ///
    Index countOfPendingDefers = 0;

    /// The clauses that can take a thrown error of the statement that lowering is at:
    /// those of each `DoCatch` whose first statement holds that statement. The clauses
    /// of an outer `DoCatch` come before those of an inner one, and the clauses of one
    /// `DoCatch` stand in the reverse of their order, so that the last clause of the
    /// list that takes a thrown error is the clause that the thrown error goes to.
    ///
    List<BlockOfCatchClause> catchClausesAround;
};

/// What a call of a function of the core module does with the instruction of its
/// operation.
///
enum class CoreOperationForm : uint8_t
{
    /// The call applies the instruction to its arguments, and the result of the
    /// instruction is the value of the call.
    ///
    Value,

    /// The function is a compound assignment, which takes its first operand as a place:
    /// the call reads the value that the place holds, applies the instruction to that
    /// value and to the second operand, and writes the result to the place. The call
    /// has no value.
    ///
    CompoundAssignment,

    /// The function is an increment or a decrement, which takes its one operand as a
    /// place: the call reads the value that the place holds, applies the instruction to
    /// that value and to the number one, and writes the result to the place. The value
    /// of the call is the result that it wrote.
    ///
    IncrementOrDecrementGivingNewValue,

    /// The same as `IncrementOrDecrementGivingNewValue`, except that the value of the
    /// call is the value that the call read.
    ///
    IncrementOrDecrementGivingOldValue,
};

/// A function of the core module that stands for one operation of the IR.
///
struct CoreOperation
{
    /// The name of the function.
    ///
    const char* name;

    /// The fixity of the function, which tells the function that negates a number from
    /// the function that subtracts one from another, and an increment before its
    /// operand from an increment after it.
    ///
    OperatorFixity fixity;

    /// The opcode of the instruction that a call of the function applies.
    ///
    IROp op;

    /// What a call of the function does with the instruction.
    ///
    CoreOperationForm form = CoreOperationForm::Value;
};

/// The operations that the functions of module scope of the core module stand for.
///
/// Lowering finds the operation of a function by the name of the function and its
/// fixity. It therefore requires two things of the core module. Each of its functions
/// of module scope has an entry here, which `Lowerer::checkCoreModule` checks. And the
/// instruction of an entry must serve every function of the name and the fixity of the
/// entry. Those functions differ only in the types of their operands: the operands of
/// one have one scalar type, or are vectors of one type, or are a vector and a value of
/// the type of its elements. The instruction takes its type from its operands, and for
/// a vector and such a value, `Lowerer::lowerCall` first makes a vector of the value.
///
const CoreOperation kCoreOperations[] = {
    {.name = "+", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Add},
    {.name = "-", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Sub},
    {.name = "*", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Mul},
    {.name = "/", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Div},
    {.name = "%", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_IRem},
    {.name = "-", .fixity = OperatorFixity::Prefix, .op = Slang::kIROp_Neg},
    {.name = "!", .fixity = OperatorFixity::Prefix, .op = Slang::kIROp_Not},
    {.name = "&", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_BitAnd},
    {.name = "|", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_BitOr},
    {.name = "^", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_BitXor},
    {.name = "<<", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Lsh},
    {.name = ">>", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Rsh},
    {.name = "~", .fixity = OperatorFixity::Prefix, .op = Slang::kIROp_BitNot},
    {.name = "==", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Eql},
    {.name = "!=", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Neq},
    {.name = "<", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Less},
    {.name = "<=", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Leq},
    {.name = ">", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Greater},
    {.name = ">=", .fixity = OperatorFixity::Infix, .op = Slang::kIROp_Geq},
    {.name = "+=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Add,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "-=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Sub,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "*=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Mul,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "/=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Div,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "%=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_IRem,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "&=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_BitAnd,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "|=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_BitOr,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "^=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_BitXor,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "<<=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Lsh,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = ">>=",
     .fixity = OperatorFixity::Infix,
     .op = Slang::kIROp_Rsh,
     .form = CoreOperationForm::CompoundAssignment},
    {.name = "++",
     .fixity = OperatorFixity::Prefix,
     .op = Slang::kIROp_Add,
     .form = CoreOperationForm::IncrementOrDecrementGivingNewValue},
    {.name = "--",
     .fixity = OperatorFixity::Prefix,
     .op = Slang::kIROp_Sub,
     .form = CoreOperationForm::IncrementOrDecrementGivingNewValue},
    {.name = "++",
     .fixity = OperatorFixity::Postfix,
     .op = Slang::kIROp_Add,
     .form = CoreOperationForm::IncrementOrDecrementGivingOldValue},
    {.name = "--",
     .fixity = OperatorFixity::Postfix,
     .op = Slang::kIROp_Sub,
     .form = CoreOperationForm::IncrementOrDecrementGivingOldValue},
};

/// Whether a function of a byte address buffer type loads a value from the buffer or
/// stores one to it.
///
enum class ByteAddressBufferAccess
{
    Load,
    Store,
};

/// What a call of a function of a byte address buffer type promises about its location
/// beyond a multiple of 4, which the core module requires of the location of every such
/// call. The instruction of the call states the promise as its alignment.
///
enum class AlignmentOfByteAddressBufferAccess
{
    /// The call promises nothing more, and its instruction states the alignment zero.
    ///
    NotPromised,

    /// The call promises a multiple of the natural alignment of the type of the value,
    /// as the core module defines that alignment.
    ///
    Natural,

    /// The call promises a multiple of the alignment that its last argument gives.
    ///
    GivenByArgument,
};

/// The operation of the IR that the functions of one name and of one number of declared
/// parameters stand for, among the functions that the byte address buffer types of the
/// core module declare.
///
struct ByteAddressBufferOperation
{
    /// The name of the functions.
    ///
    const char* name;

    /// The number of declared parameters of each of the functions, which does not count
    /// the instance: a location, a value for a function that stores, and an alignment
    /// for a function that takes one.
    ///
    Index paramCount;

    /// Whether the instruction loads a value or stores one.
    ///
    ByteAddressBufferAccess access;

    /// What a call of one of the functions promises about its location.
    ///
    AlignmentOfByteAddressBufferAccess alignment;
};

/// The operations that the functions of the byte address buffer types stand for.
///
/// Lowering finds the operation of a function by the name of the function and the
/// number of its declared parameters. It therefore requires three things of the
/// functions that a byte address buffer type declares:
///
/// - Each function has an entry here, which `Lowerer::checkCoreModule` checks.
/// - The entry serves every function of its name and of its number of declared
///   parameters, as the entry of `Load` with one parameter serves the `Load` of an
///   `Int` location, the `Load` of a `UInt` location and the generic `Load` of both
///   structs. Those functions differ only in the types of their parameters and of their
///   results.
/// - A function takes a location, then the value when it stores, and then the alignment
///   when it takes one.
///
/// Nothing checks the second and the third of these.
///
const ByteAddressBufferOperation kByteAddressBufferOperations[] = {
    {.name = "Load",
     .paramCount = 1,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::NotPromised},
    {.name = "Load2",
     .paramCount = 1,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::NotPromised},
    {.name = "Load3",
     .paramCount = 1,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::NotPromised},
    {.name = "Load4",
     .paramCount = 1,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::NotPromised},
    {.name = "LoadAligned",
     .paramCount = 1,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::Natural},
    {.name = "LoadAligned",
     .paramCount = 2,
     .access = ByteAddressBufferAccess::Load,
     .alignment = AlignmentOfByteAddressBufferAccess::GivenByArgument},
    {.name = "Store",
     .paramCount = 2,
     .access = ByteAddressBufferAccess::Store,
     .alignment = AlignmentOfByteAddressBufferAccess::NotPromised},
    {.name = "Store",
     .paramCount = 3,
     .access = ByteAddressBufferAccess::Store,
     .alignment = AlignmentOfByteAddressBufferAccess::GivenByArgument},
    {.name = "StoreAligned",
     .paramCount = 2,
     .access = ByteAddressBufferAccess::Store,
     .alignment = AlignmentOfByteAddressBufferAccess::Natural},
};

/// The object that lowers one module.
///
class Lowerer
{
public:
    Lowerer(
        const CompileScope& compileScope,
        ConstArrayView<EntryPointDecorations> decorationsOfEntryPoints,
        ConstArrayView<ExportOfDeclaration> exportsOfDeclarations,
        IRModule* irModule,
        DiagnosticSink* sink)
        : m_compileScope(compileScope)
        , m_decorationsOfEntryPoints(decorationsOfEntryPoints)
        , m_exportsOfDeclarations(exportsOfDeclarations)
        , m_irModule(irModule)
        , m_sink(sink)
        , m_builder(irModule)
    {
        m_builder.setInsertInto(irModule);
        checkCoreModule();
    }

    /// Lower each declaration of `scope`, which is the member scope of a module or of
    /// a struct.
    ///
    void lowerDeclarationsOfScope(const Scope* scope)
    {
        for (const DeclBinding* binding : scope->bindings)
            lowerDeclaration(binding);
    }

    /// Lower the body of each function that the queue holds, until the queue is empty.
    ///
    void lowerQueuedBodies()
    {
        // The body of one function can be the first use of another function, which
        // then joins the queue, so we walk the queue by index while it grows.
        //
        for (Index i = 0; i < m_queuedCallables.getCount(); i++)
        {
            // The queue can move its entries when it grows, so we work on a copy.
            //
            const QueuedCallable callable = m_queuedCallables[i];
            lowerBodyOfCallable(callable);
        }
    }

private:
    //
    // ## Declarations
    //

    /// Lower the declaration of `binding`, and the declarations that it holds.
    ///
    void lowerDeclaration(const DeclBinding* binding)
    {
        // The generics that we build have an IR parameter for each declared parameter
        // that is a type parameter or a value parameter, and for the witness parameter
        // of each constraint. They have none yet for a pack parameter, and the HIR
        // holds nothing for a `where` clause whose proposition is no conformance
        // proposition. We report the whole of a generic declaration that has either
        // of the two, with the declarations that it holds. Nothing that we lower
        // uses such a declaration from outside it, because the checker reports each
        // term of a signature or of a body that gives the declaration generic
        // arguments.
        //
        const bool isGeneric = binding->content->contentClass == DeclContentClass::Generic;
        if (isGeneric && !doesCheckerTakeGenericArgumentsFor(binding))
        {
            reportUnsupportedDeclaration(binding);
            return;
        }

        const DeclContent* content = getLeafContent(binding);
        switch (content->contentClass)
        {
        // A nominal type declaration holds its conformances and its members, and
        // lowering them is part of lowering the declaration.
        //
        case DeclContentClass::Struct:
        case DeclContentClass::Enum:
            getInstOfTypeDeclaration(binding);
            lowerDeclarationsOfScope(content->memberScope);
            return;

        // Lowering creates the instructions of the requirements of an interface when
        // it creates the interface type.
        //
        case DeclContentClass::Interface:
            getInstOfTypeDeclaration(binding);
            return;

        // An extension has no instruction of its own. It holds its conformances and its
        // members, which we lower as we lower those of a nominal type declaration. A
        // conformance of the extension can share its witness table with a conformance
        // that the declaration of the extended type states, and we then lower that
        // conformance first, as `lowerConformancesOfDeclarationOfExtendedType`
        // explains.
        //
        case DeclContentClass::Extension:
            if (canExtensionShareWitnessTableWithDeclarationOfExtendedType(binding))
                lowerConformancesOfDeclarationOfExtendedType(binding);
            lowerDeclarationsOfScope(content->memberScope);
            return;

        case DeclContentClass::Conformance:
            getInstOfConformance(binding);
            return;

        case DeclContentClass::Func:
        case DeclContentClass::Constructor:
            getInstOfCallable(binding);
            return;

        // An entry point and a variable with a storage rate that have generic
        // parameters in scope would need generics of their own, which we do not build
        // for them yet.
        //
        case DeclContentClass::EntryPoint:
            if (canNameGenericParams(binding))
                break;
            getInstOfCallable(binding);
            return;

        case DeclContentClass::StrandVar:
        case DeclContentClass::GroupSharedVar:
        case DeclContentClass::GlobalVar:
            if (canNameGenericParams(binding))
                break;
            getVariableWithStorageRate(binding);
            return;

        case DeclContentClass::CompileTimeConstant:
            getCompileTimeConstant(binding);
            return;

        // The validation of declarations allows a program parameter in a module only,
        // so it can name no generic parameter.
        //
        case DeclContentClass::ProgramParam:
            SLANG_ASSERT(!canNameGenericParams(binding));
            getProgramParam(binding);
            return;

        // Lowering creates the instructions of a field when it creates the struct type
        // that holds the field, and a type alias has none: every use of an alias is
        // already the type that it names. A case of an enum has none either: a use
        // of a case is the value that the case stands for.
        //
        case DeclContentClass::Field:
        case DeclContentClass::TypeAlias:
        case DeclContentClass::EnumCase:
            return;

        default:
            break;
        }
        reportUnsupportedDeclaration(binding);
    }

    /// Get the instruction that a use of the type declaration of `binding` refers to:
    /// the IR type, or the outermost of the IR generics that hold it.
    ///
    IRInst* getInstOfTypeDeclaration(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        // An interface becomes an interface type, whichever module declares it: a
        // module names an interface of the core module as the constraint of a generic
        // parameter, and lowering creates the interface type in the module that names
        // it. Any other type declaration of the core module that arrives here is a core
        // type without generic parameters, which the IR has a type of its own for. A
        // generic core type does not arrive here: it is a type only at generic
        // arguments, and `lowerType` lowers such a type before it asks for the
        // instruction of a declaration.
        //
        const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
        IRInst* type = nullptr;
        if (contentClass == DeclContentClass::Interface)
        {
            return createInterface(binding);
        }
        else if (isMemberOfCoreModule(binding))
        {
            type = getTypeOfCoreTypeWithoutGenericParameters(getCoreTypeOfDeclaration(binding));
        }
        else if (contentClass == DeclContentClass::Struct)
        {
            return createStruct(binding);
        }
        else if (contentClass == DeclContentClass::Enum)
        {
            return createEnum(binding);
        }
        else
        {
            // `void` stands for a type that we cannot lower in the instructions that
            // use it, so that lowering can go on to the rest of the module.
            //
            reportUnsupportedDeclaration(binding);
            type = m_builder.getVoidType();
        }
        m_instsOfDeclarations.add(binding, type);
        return type;
    }

    //
    // ## Generics
    //

    /// Get the binding of the declaration that holds the declaration of `binding`, or
    /// null when `binding` is the binding of a module.
    ///
    static const DeclBinding* getBindingOfContainer(const DeclBinding* binding)
    {
        const Scope* scope = binding->scope;
        if (!scope)
            return nullptr;
        return scope->owner->binding;
    }

    /// Get the binding of the nominal type declaration that declares the extended type
    /// of the extension `extension`.
    ///
    const DeclBinding* getDeclarationOfExtendedType(const DeclBinding* extension)
    {
        const Value* extendedType = getFact(Analysis::ExtendedType, extension).value;
        SLANG_ASSERT(isNominalType(extendedType));
        return getBindingOfPath(extendedType);
    }

    /// Can a conformance that the extension `extension` states share its witness table
    /// with a conformance that the declaration of the extended type of the extension
    /// states?
    ///
    /// That is so when neither of the two declarations can name a generic parameter,
    /// and one module holds both.
    ///
    bool canExtensionShareWitnessTableWithDeclarationOfExtendedType(const DeclBinding* extension)
    {
        // Two stated conformances of one nominal type can state the same proposition,
        // which the checker does not report yet. The IR holds one witness table for an
        // interface type and a conforming type, so the two conformances lower to one
        // table, unless one of them lies in an IR generic: two tables are one
        // instruction only when neither does. Only an extension and a nominal type
        // declaration that can name no generic parameter are therefore in question.
        //
        if (canNameGenericParams(extension))
            return false;
        const DeclBinding* declaration = getDeclarationOfExtendedType(extension);
        if (canNameGenericParams(declaration))
            return false;

        // The conformances of a declaration of another module are lowered with that
        // module.
        //
        return getMemberScopeOfModuleAround(declaration) == getMemberScopeOfModuleAround(extension);
    }

    /// Lower each conformance that the declaration of the extended type of the
    /// extension `extension` states.
    ///
    void lowerConformancesOfDeclarationOfExtendedType(const DeclBinding* extension)
    {
        // Where a conformance of the declaration and a conformance of the extension
        // share a witness table, `addEntriesOfWitnessTable` needs the one that the
        // checker takes as the witness of their proposition to be lowered first. The
        // checker takes the first of them in the order of the stated conformances, in
        // which the conformances of the nominal type declaration stand before those of
        // an extension, wherever the extension stands in the source text. We therefore
        // lower the conformances of the declaration before the walk lowers those of the
        // extension. No use has lowered a conformance of the extension before that,
        // because a use names the witness that the checker takes.
        //
        // Two extensions of one module need no such step: the walk over the
        // declarations and the order of the stated conformances both follow the source
        // text.
        //
        const DeclBinding* declaration = getDeclarationOfExtendedType(extension);
        for (const DeclBinding* member : getLeafContent(declaration)->memberScope->bindings)
        {
            if (member->content->contentClass == DeclContentClass::Conformance)
                getInstOfConformance(member);
        }
    }

    /// Get the member scope of the module that holds the declaration of `binding`,
    /// which is the outermost scope around the declaration.
    ///
    static const Scope* getMemberScopeOfModuleAround(const DeclBinding* binding)
    {
        const Scope* scope = binding->scope;
        SLANG_ASSERT(scope);
        while (scope->parent)
            scope = scope->parent;
        return scope;
    }

    /// Can the declaration of `binding` name a generic parameter: is it generic, or does
    /// it lie in a generic declaration?
    ///
    static bool canNameGenericParams(const DeclBinding* binding)
    {
        for (const DeclBinding* declaration = binding; declaration;
             declaration = getBindingOfContainer(declaration))
        {
            if (declaration->content->contentClass == DeclContentClass::Generic)
                return true;
        }
        return false;
    }

    //
    // Lowering a type can lead back to the declaration whose instruction is being
    // created: the type of a witness parameter names an interface at generic
    // arguments, a generic argument can take a conformance as a witness, and a witness
    // table names the functions that satisfy the requirements of its interface. Each
    // function that creates the instruction of a struct, of an enum, of an interface,
    // of a callable or of a conformance therefore records that instruction before
    // it lowers a type for the declaration, in three steps:
    //
    // - `beginGenericsAndRecordOutermost` creates the IR generics of the declaration
    //   and their parameters, and records the outermost generic as the instruction
    //   that a use of the declaration refers to, before it lowers the type of a
    //   parameter.
    // - The function creates the type, the function, the witness table or the constant
    //   of the declaration inside those generics, and
    //   `recordInstUnlessGenericIsRecorded` records it for a declaration without
    //   generics, before the function lowers a part of the declaration.
    // - `endGenerics` gives each generic its value.
    //
    // A conformance without generics departs from that order. A witness table names its
    // interface and its conforming type from the start, so `getInstOfConformance`
    // lowers both before it creates the table, and then looks whether lowering them has
    // created the table. The function for a variable with a storage rate lowers the
    // type of the variable first, because that type cannot mention the variable, and
    // the function for a compile-time constant lowers the type and the value of the
    // constant before it creates the IR constant, because the checker reports a
    // constant whose type or value needs the constant itself.
    //

    /// Start the IR generics that hold the instructions of the declaration of
    /// `binding`, and fill in `generics` with them: one generic for the declaration
    /// itself when it is generic, inside one for each generic declaration that it lies
    /// in. `generics` is left without generics for a declaration that can name no
    /// generic parameter.
    ///
    /// Each generic has a parameter for each generic parameter of its generic
    /// declaration, and still lacks the instruction that returns its value, which
    /// `endGenerics` adds. For a declaration that has generics, the function records
    /// the outermost one as the instruction that a use of the declaration refers to.
    /// The declaration must have no instruction yet.
    ///
    void beginGenericsAndRecordOutermost(
        const DeclBinding* binding,
        GenericsOfDeclaration& generics)
    {
        // We find the generic declarations from the declaration outward, and the
        // generic of an outer one holds the generic of an inner one.
        //
        for (const DeclBinding* declaration = binding; declaration;
             declaration = getBindingOfContainer(declaration))
        {
            if (declaration->content->contentClass == DeclContentClass::Generic)
                generics.contents.add(declaration->content);
        }
        generics.contents.reverse();

        generics.builder = IRBuilder(m_irModule);
        generics.builder.setInsertInto(m_irModule);
        for (const DeclContent* content : generics.contents)
        {
            IRGeneric* generic = generics.builder.emitGeneric();
            addNameHint(generic, binding);
            addBlockWithParamsOfGeneric(generics.builder, generic, content, generics.environment);
            generics.irGenerics.add(generic);
        }
        if (generics.irGenerics.getCount() == 0)
            return;

        // The type of a witness parameter can lead back to the declaration, so we
        // record the outermost generic before we lower one.
        //
        m_instsOfDeclarations.add(binding, generics.irGenerics[0]);
        for (const DeclContent* content : generics.contents)
            setTypesOfWitnessParams(content, generics.environment);
    }

    /// Give `generic` its block, with an IR parameter for each generic parameter of
    /// `content`, a generic content. The function adds each parameter to `environment`,
    /// and leaves `builder` at the end of the block.
    ///
    /// The IR parameter of a witness parameter has no type yet, and
    /// `setTypesOfWitnessParams` gives it one.
    ///
    void addBlockWithParamsOfGeneric(
        IRBuilder& builder,
        IRGeneric* generic,
        const DeclContent* content,
        GenericEnvironment& environment)
    {
        // `lowerDeclaration` lowers a generic declaration only when each of its
        // declared parameters is a type parameter or a value parameter. The parameter
        // scope holds those parameters, and after them the witness parameter of each
        // constraint.
        //
        builder.setInsertInto(generic);
        builder.setInsertInto(builder.emitBlock());
        for (const DeclBinding* parameter : content->parameterScope->bindings)
        {
            IRType* typeOfParam = nullptr;
            switch (parameter->content->contentClass)
            {
            case DeclContentClass::GenericTypeParam:
                typeOfParam = builder.getTypeType();
                break;

            // The IR parameter of a value parameter has the type that the parameter
            // states. The checker accepts only `Int` and an enum type that states no
            // generic arguments as that type, so the type mentions no generic parameter
            // and needs no generic environment.
            //
            case DeclContentClass::GenericValueParam:
                typeOfParam = lowerType(
                    m_emptyGenericEnvironment,
                    getFact(Analysis::Signature, parameter).value);
                break;

            default:
                SLANG_ASSERT(parameter->content->contentClass == DeclContentClass::WitnessParam);
                break;
            }
            IRInst* param = builder.emitParam(typeOfParam);
            addNameHint(param, parameter);
            environment.add(parameter, param);
        }
    }

    /// Give the IR parameter of each witness parameter of `content`, a generic content,
    /// its type. `environment` must hold the IR parameter of each generic parameter
    /// of `content` and of the generic contents around it.
    ///
    void setTypesOfWitnessParams(const DeclContent* content, const GenericEnvironment& environment)
    {
        // The IR parameter of a witness parameter takes a witness table of the
        // interface that the constraint names, which the fact of `Signature` about
        // the witness parameter states as a proposition.
        //
        // The generic arguments of that interface can mention any generic parameter
        // of the content, a witness parameter that stands later in the scope
        // included: in `func f<U : J<V<T>>, T : I>()`, with `struct V<X : I>`, the
        // type `V<T>` takes the witness that `T` conforms to `I`. The parameters
        // therefore all exist before one of them gets its type. The IR accepts a
        // parameter of a generic whose type stands after it in the block of the
        // generic: the IR validator makes that exception to its rule that an
        // operand stands before its user, in `canRelaxInstOrderRule`.
        //
        for (const DeclBinding* parameter : content->parameterScope->bindings)
        {
            if (parameter->content->contentClass != DeclContentClass::WitnessParam)
                continue;
            const Value* proposition = getFact(Analysis::Signature, parameter).value;
            environment.getValue(parameter)->setFullType(lowerType(environment, proposition));
        }
    }

    /// Get the instruction that a use of a declaration refers to, when `generics` holds
    /// the generics of the declaration and `innermostInst` is the instruction that
    /// those generics hold, which is the type, the function or the witness table
    /// itself: the outermost generic, or `innermostInst` for a declaration without
    /// generics.
    ///
    static IRInst* getOutermostInst(const GenericsOfDeclaration& generics, IRInst* innermostInst)
    {
        if (generics.irGenerics.getCount() == 0)
            return innermostInst;
        return generics.irGenerics[0];
    }

    /// Record the instruction that a use of the declaration of `binding` refers to,
    /// unless `beginGenericsAndRecordOutermost` has recorded it, and return that instruction.
    ///
    /// `generics` holds the generics of the declaration, and `innermostInst` is the
    /// instruction that those generics hold. `beginGenericsAndRecordOutermost` has recorded the
    /// outermost generic of a declaration that has generics, so this function
    /// records `innermostInst` for a declaration without generics.
    ///
    IRInst* recordInstUnlessGenericIsRecorded(
        const DeclBinding* binding,
        const GenericsOfDeclaration& generics,
        IRInst* innermostInst)
    {
        if (generics.irGenerics.getCount() == 0)
            m_instsOfDeclarations.add(binding, innermostInst);
        return getOutermostInst(generics, innermostInst);
    }

    /// End the generics of `generics`: make `innermostInst`, the type, the function or
    /// the witness table of their declaration, the value of the innermost generic, and
    /// each generic the value of the generic around it.
    ///
    /// `typeOfDeclaration` is the value of the HIR that states the type of
    /// `innermostInst`: the function type of a callable, or the proposition of a
    /// conformance. It is null when the declaration is a type.
    ///
    void endGenerics(
        const GenericsOfDeclaration& generics,
        IRInst* innermostInst,
        const Value* typeOfDeclaration)
    {
        IRInst* value = innermostInst;
        for (Index i = generics.irGenerics.getCount() - 1; i >= 0; i--)
        {
            IRGeneric* generic = generics.irGenerics[i];
            if (typeOfDeclaration)
            {
                // The type of a generic around a function or a witness table is a
                // generic of its own, which gives the type of the function or of the
                // table at each choice of arguments.
                //
                generic->setFullType(createTypeOfGeneric(generics, i, typeOfDeclaration));
            }
            else
            {
                // The type of a generic around a struct, an enum or an interface is
                // the kind of types, whether the value of the generic is the type or
                // another generic around it.
                //
                generic->setFullType(m_builder.getTypeKind());
            }

            IRBuilder builder(m_irModule);
            builder.setInsertInto(generic->getFirstBlock());
            builder.emitReturn(value);
            value = generic;
        }
    }

    /// Create the type of the generic of `generics` with the index `indexOfGeneric`,
    /// for a declaration whose type `typeOfDeclaration` states: the function type of a
    /// callable, or the proposition of a conformance.
    ///
    /// The type is a generic that takes the parameters of that generic, and that holds
    /// such a generic for each generic inside it. The value of the innermost one is the
    /// IR type of `typeOfDeclaration` at those parameters.
    ///
    IRType* createTypeOfGeneric(
        const GenericsOfDeclaration& generics,
        Index indexOfGeneric,
        const Value* typeOfDeclaration)
    {
        // The type can name the generic parameters of every generic of `generics`. We
        // create the type directly before the generic at `indexOfGeneric`, and so
        // inside each generic around that one. For a generic parameter of a generic
        // around that one, the type therefore uses the IR parameter that `generics`
        // holds.
        //
        GenericEnvironment environment;
        for (Index i = 0; i < indexOfGeneric; i++)
        {
            for (const DeclBinding* parameter : generics.contents[i]->parameterScope->bindings)
                environment.add(parameter, generics.environment.getValue(parameter));
        }

        // For the generic at `indexOfGeneric` and for each generic inside it, the type
        // gets a generic of its own, with IR parameters of its own.
        //
        IRBuilder builder(m_irModule);
        builder.setInsertBefore(generics.irGenerics[indexOfGeneric]);
        List<IRGeneric*> typeGenerics;
        for (Index i = indexOfGeneric; i < generics.contents.getCount(); i++)
        {
            IRGeneric* typeGeneric = builder.emitGeneric();
            typeGeneric->setFullType(builder.getGenericKind());
            addBlockWithParamsOfGeneric(builder, typeGeneric, generics.contents[i], environment);
            typeGenerics.add(typeGeneric);
        }
        for (Index i = indexOfGeneric; i < generics.contents.getCount(); i++)
            setTypesOfWitnessParams(generics.contents[i], environment);

        IRInst* value = lowerType(environment, typeOfDeclaration);
        for (Index i = typeGenerics.getCount() - 1; i >= 0; i--)
        {
            builder.setInsertInto(typeGenerics[i]->getFirstBlock());
            builder.emitReturn(value);
            value = typeGenerics[i];
        }
        return static_cast<IRType*>(value);
    }

    /// Get what the instruction `outermostInst` is at the generic arguments of the path
    /// `reference`, in code with the generic environment `genericEnvironment`.
    ///
    /// `outermostInst` is the instruction that a use of the declaration of `reference`
    /// refers to, and `type` is the IR type of what the reference names. The result is
    /// `outermostInst` itself for a reference without generic arguments.
    ///
    IRInst* specializeForReference(
        const GenericEnvironment& genericEnvironment,
        const Value* reference,
        IRInst* outermostInst,
        IRType* type)
    {
        // The stand-in for a declaration that we could not lower is no generic, and
        // stands for the declaration at any arguments.
        //
        if (m_reportedDeclarations.contains(getBindingOfPath(reference)))
            return outermostInst;

        // The path holds the arguments of the innermost generic declaration first, and
        // the IR applies those of the outermost generic first: a generic gives the
        // generic inside it, until the innermost gives the declaration.
        //
        List<const Value*> specializedParts;
        for (const Value* part = reference; part; part = getBaseOfPath(part))
        {
            if (part->valueClass == ValueClass::SpecializedValue)
                specializedParts.add(part);
        }

        IRInst* inst = outermostInst;
        for (Index i = specializedParts.getCount() - 1; i >= 0; i--)
        {
            List<IRInst*> arguments;
            lowerGenericArguments(genericEnvironment, specializedParts[i], arguments);
            IRType* typeOfInst = i == 0 ? type : m_builder.getGenericKind();
            inst = m_builder.emitSpecializeInst(typeOfInst, inst, arguments);
        }
        return inst;
    }

    /// Add to `outArguments` the instruction of each generic argument of
    /// `specializedValue`, a `SpecializedValue`, in the order of the arguments, in code
    /// with the generic environment `genericEnvironment`.
    ///
    void lowerGenericArguments(
        const GenericEnvironment& genericEnvironment,
        const Value* specializedValue,
        List<IRInst*>& outArguments)
    {
        // The argument of a type parameter is a type, the argument of a value
        // parameter is a compile-time value, and the argument of the witness
        // parameter of a constraint is a witness.
        //
        const ConstArrayView<const DeclBinding*> parameters =
            getBindingOfPath(specializedValue)->content->parameterScope->bindings;
        const ConstArrayView<const Value*> arguments =
            getArgumentsOfSpecializedValue(specializedValue);
        SLANG_ASSERT(parameters.getCount() == arguments.getCount());
        for (Index i = 0; i < parameters.getCount(); i++)
        {
            switch (parameters[i]->content->contentClass)
            {
            case DeclContentClass::WitnessParam:
                outArguments.add(lowerWitness(genericEnvironment, arguments[i]));
                break;

            case DeclContentClass::GenericValueParam:
                outArguments.add(lowerCompileTimeValue(genericEnvironment, arguments[i]));
                break;

            default:
                SLANG_ASSERT(
                    parameters[i]->content->contentClass == DeclContentClass::GenericTypeParam);
                outArguments.add(lowerType(genericEnvironment, arguments[i]));
                break;
            }
        }
    }

    /// Get the instruction of the compile-time value `value`, in code with the generic
    /// environment `genericEnvironment`:
    ///
    /// - For a constant, its IR constant.
    /// - For an enum case, the IR constant that stands for the case.
    /// - For a generic value parameter, the instruction that `genericEnvironment` gives
    ///   it.
    /// - For a stuck call, what `lowerStuckCall` gives.
    ///
    IRInst* lowerCompileTimeValue(const GenericEnvironment& genericEnvironment, const Value* value)
    {
        if (isValueOfClass(value, ValueClass::CallValue))
            return lowerStuckCall(genericEnvironment, value);
        if (!isValueOfClass(value, ValueClass::Path))
            return lowerConstant(value);
        const DeclBinding* binding = getBindingOfPath(value);
        if (binding->content->contentClass == DeclContentClass::GenericValueParam)
            return genericEnvironment.getValue(binding);

        // An enum case as a generic argument is a constant of the IR, so that two uses
        // of one case are one instruction, and two references to a generic declaration
        // at the same case are one type. The constant is the number that
        // `lowerEnumCase` gives the case, with the type of the enum, whose generic
        // arguments the path to the case states.
        //
        SLANG_ASSERT(getLeafContent(binding)->contentClass == DeclContentClass::EnumCase);
        return m_builder.getIntValue(
            lowerType(genericEnvironment, getBaseOfPath(value)),
            getCountOfEnumCasesBefore(binding));
    }

    /// Try to get the integer of each instruction of `operands`.
    ///
    /// Returns true, and sets `outIntegers` to the integers in the order of the
    /// operands, when every operand is an integer literal of the IR. Returns false in
    /// every other case, and `outIntegers` then holds nothing of use.
    ///
    static bool tryGetIntegersOfLiterals(const List<IRInst*>& operands, List<int64_t>& outIntegers)
    {
        outIntegers.clear();
        for (IRInst* operand : operands)
        {
            auto literal = Slang::as<Slang::IRIntLit>(operand);
            if (!literal)
                return false;
            outIntegers.add(literal->getValue());
        }
        return true;
    }

    /// Get the instruction of the stuck call `call`, in code with the generic
    /// environment `genericEnvironment`: an IR constant when the instruction of each
    /// argument is a constant for which the operation of the call gives a value, and
    /// the instruction of the IR that performs the operation at compile time otherwise.
    ///
    IRInst* lowerStuckCall(const GenericEnvironment& genericEnvironment, const Value* call)
    {
        // The arguments of a stuck call are compile-time values themselves, so their
        // instructions are IR constants, parameters of IR generics, and the
        // instructions of other stuck calls.
        //
        IRType* type = lowerType(genericEnvironment, getStoredClassifier(call));
        List<IRInst*> operands;
        for (const Value* argument : getArgumentsOfCallValue(call))
            operands.add(lowerCompileTimeValue(genericEnvironment, argument));

        // A generic environment can give a constant for a generic value parameter, as
        // the environment at a reference to a generic declaration does. When it gives a
        // constant for every generic value parameter that a stuck call depends on, the
        // operands of the call are all constants. We compute the result of such a call
        // as the value table does for a call with constant arguments, so that the
        // argument `N + 1` at an `N` of 3 and the argument `4` are one IR constant.
        //
        const KnownOperation operation =
            findKnownOperationOfFunction(getBindingOfPath(getCalleeOfCallValue(call)));
        List<int64_t> integers;
        if (tryGetIntegersOfLiterals(operands, integers))
        {
            int64_t result = 0;
            const bool hasResult = tryComputeKnownOperation(
                operation,
                makeConstArrayView(integers.getBuffer(), integers.getCount()),
                result);
            if (hasResult)
                return m_builder.getIntValue(type, result);
        }

        // For every other call, we emit the `constexpr` instruction of its operation.
        // Like a type, such an instruction is hoistable, as `lowering.md` describes:
        // the builder gives one instruction for one operation at the same operands, and
        // it places that instruction in the block of the innermost IR generic that
        // defines one of the operands, after the parameters of the generic and after
        // those operands. An instruction whose operands are all constants is therefore
        // an instruction of the module. The passes over the IR compute the result when
        // the operands have become constants, and they report an operation that gives
        // no value for its operands, such as a division by zero.
        //
        switch (operation)
        {
        case KnownOperation::Add:
            return m_builder.emitConstexprAdd(type, operands[0], operands[1]);

        case KnownOperation::Subtract:
            return m_builder.emitConstexprSub(type, operands[0], operands[1]);

        case KnownOperation::Multiply:
            return m_builder.emitConstexprMul(type, operands[0], operands[1]);

        case KnownOperation::Divide:
            return m_builder.emitConstexprDiv(type, operands[0], operands[1]);

        case KnownOperation::Remainder:
            return m_builder.emitConstexprIRem(type, operands[0], operands[1]);

        case KnownOperation::Negate:
            return m_builder.emitConstexprNeg(type, operands[0]);

        default:
            break;
        }
        SLANG_UNREACHABLE("a stuck call of a function that states no known operation");
    }

    /// Get the instruction of the witness that the path `witness` refers to, in code
    /// with the generic environment `genericEnvironment`:
    ///
    /// - For a conformance of a nominal type, its witness table, or a `specialize`
    ///   instruction of the IR generic that holds the table.
    /// - For a witness parameter, the instruction that `genericEnvironment` gives it:
    ///   an IR parameter of a generic, the instruction of a generic argument, or the
    ///   `thisTypeWitness` of an interface type.
    /// - For a conformance requirement through a witness, a `lookupWitness`
    ///   instruction. An implied witness is such a reference, through the witness of a
    ///   conformance of a nominal type, whose witness table holds the witness table of
    ///   the implied conformance for the key of the requirement.
    ///
    IRInst* lowerWitness(const GenericEnvironment& genericEnvironment, const Value* witness)
    {
        // The witness of a conformance requirement through another witness is what
        // the witness table of that witness holds for the key of the requirement.
        //
        if (witness->valueClass == ValueClass::DynamicMemberRef)
        {
            return emitLookupOfWitnessThroughWitness(
                witness,
                getEnvironmentAndWitnessAtRequirement(genericEnvironment, witness));
        }
        const DeclBinding* binding = getBindingOfPath(witness);

        // A witness parameter is the instruction that the generic environment gives
        // for it.
        //
        if (binding->content->contentClass == DeclContentClass::WitnessParam)
            return genericEnvironment.getValue(binding);

        // Any other witness is a conformance of a nominal type, at the generic
        // arguments of the path. The proposition of the conformance states the type of
        // its witness table in terms of the generic parameters that the stating
        // declaration can name, so we lower it with the argument of the path for each
        // of those parameters.
        //
        SLANG_ASSERT(binding->content->contentClass == DeclContentClass::Conformance);
        const Value* proposition = getFact(Analysis::ConformanceTarget, binding).value;
        IRType* typeOfWitnessTable =
            lowerType(getGenericEnvironmentAtReference(genericEnvironment, witness), proposition);
        return specializeForReference(
            genericEnvironment,
            witness,
            getInstOfConformance(binding),
            typeOfWitnessTable);
    }

    //
    // ## Types and Callables
    //

    /// Create the IR type of the enum of `binding`, record the instruction that a use
    /// of the enum refers to, and return that instruction.
    ///
    IRInst* createEnum(const DeclBinding* binding)
    {
        // An enum is a type whose values are the values of its tag type that its cases
        // stand for. The tag type is `Int` unless the enum states another in its bases
        // clause, and the checker reports an enum that states one, so the tag type
        // of an enum that we lower is `Int`. In an enum whose cases state no values,
        // a case stands for the number of the cases before it. We do not read the
        // value that a case states yet, so we report a case that states one, and
        // lower it as if it stated none. The other members of an enum are its
        // conformances and members of the kinds that a struct can hold too, such as
        // functions, and the walk over the declarations lowers those.
        //
        for (const DeclBinding* member : getLeafContent(binding)->memberScope->bindings)
        {
            if (member->content->contentClass != DeclContentClass::EnumCase)
                continue;
            if (doesEnumCaseStateValue(member))
                reportNotSupported("an enum case that states its value", getRangeToReport(member));
        }

        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));
        IRType* enumType = generics.builder.createEnumType(m_builder.getIntType());
        addNameHint(enumType, binding);
        IRInst* instOfEnum = recordInstUnlessGenericIsRecorded(binding, generics, enumType);
        endGenerics(generics, enumType, nullptr);
        return instOfEnum;
    }

    /// Does the declaration of `enumCase`, an enum case, state the value that the case
    /// stands for?
    ///
    static bool doesEnumCaseStateValue(const DeclBinding* enumCase)
    {
        // The grammar has two forms for a case: an entry of a list of cases, and a
        // declaration with the keyword `case`.
        //
        if (auto caseOfList = as<CSTEnumCase>(enumCase->syntaxNode))
            return caseOfList->initialValue != nullptr;
        auto caseDeclaration = as<CSTEnumCaseDeclaration>(enumCase->syntaxNode);
        SLANG_ASSERT(caseDeclaration);
        return caseDeclaration->initialValue != nullptr;
    }

    /// Get the number of the enum cases that stand before `enumCase` in its enum.
    ///
    static Index getCountOfEnumCasesBefore(const DeclBinding* enumCase)
    {
        // The bindings of a scope are in the order of the source text, so the cases
        // that we meet before `enumCase` are the cases that stand before it. We count
        // the cases alone, so that the count does not depend on what else the scope of
        // an enum holds.
        //
        Index count = 0;
        for (const DeclBinding* member : enumCase->scope->bindings)
        {
            if (member == enumCase)
                return count;
            if (getLeafContent(member)->contentClass == DeclContentClass::EnumCase)
                count++;
        }
        SLANG_UNREACHABLE("an enum case that the scope of its enum does not hold");
    }

    /// Get the IR value of the enum case that the `ValueExpr` `node` refers to, in the
    /// code of `code`.
    ///
    IRInst* lowerEnumCase(CodeContext& code, const BodyNode* node)
    {
        // We lower a use of a case to the number that the case stands for, as an `Int`
        // that the code converts to the type of the enum, which is the type of the
        // node. `createEnum` lowers every enum as one whose cases state no values, in
        // which that number is the number of the cases before the case.
        //
        const DeclBinding* enumCase = getBindingOfPath(node->value);
        SLANG_ASSERT(getLeafContent(enumCase)->contentClass == DeclContentClass::EnumCase);
        IRInst* tag =
            m_builder.getIntValue(m_builder.getIntType(), getCountOfEnumCasesBefore(enumCase));
        return code.builder.emitIntrinsicInst(
            lowerType(code.genericEnvironment, node->classifier),
            Slang::kIROp_CastIntToEnum,
            1,
            &tag);
    }

    /// Lower the `DefaultValue` expression `node` at the end of the code of `code`, and
    /// return the instruction of the value. `calleeReference` is the reference to the
    /// callable whose call passes the default value.
    ///
    IRInst* lowerDefaultValue(CodeContext& code, const BodyNode* node, const Value* calleeReference)
    {
        // The default value of a parameter is an expression that names no parameter, no
        // local variable and no instance, so it means the same wherever the program
        // evaluates it, and we lower it where the call stands. The analysis
        // `Initializer` makes that so: it looks up the names of a default value from the
        // scope around the callable, and checks the value without an instance. Its body
        // nodes came from the syntax tree of the declaration of the parameter, which can
        // be another tree than that of the code around the call, so the code context
        // names that tree while we lower the expression.
        //
        // The expression is also stated in terms of the generic parameters that the
        // callable can name, and the call gives each of them an argument. While we
        // lower the expression, the generic environment of the code therefore gives
        // the instruction of its argument for each of those parameters.
        //
        const BodyNode* defaultValue = getFact(Analysis::Initializer, node->binding).node;
        SLANG_ASSERT(defaultValue);
        const SyntaxTree* treeOfCode = code.tree;
        const GenericEnvironment genericEnvironmentOfCode = code.genericEnvironment;
        code.tree = node->binding->tree;
        code.genericEnvironment =
            getGenericEnvironmentAtCallee(genericEnvironmentOfCode, calleeReference);
        IRInst* value = lowerExpr(code, defaultValue);
        code.tree = treeOfCode;
        code.genericEnvironment = genericEnvironmentOfCode;
        return value;
    }

    /// Get the generic environment that a call gives the callable that
    /// `calleeReference` refers to: the table from each generic parameter that the
    /// callable can name to the instruction of the argument that the call gives it.
    /// For a requirement of an interface, the table also gives the instructions of
    /// the conforming type and of the self witness parameter of the interface.
    /// `genericEnvironment` is the generic environment of the code that holds the call.
    ///
    GenericEnvironment getGenericEnvironmentAtCallee(
        const GenericEnvironment& genericEnvironment,
        const Value* calleeReference)
    {
        // A reference to a requirement through a witness states no generic arguments
        // on its path: the proposition of its witness states them. Any other
        // reference states its generic arguments on its path.
        //
        if (calleeReference->valueClass != ValueClass::DynamicMemberRef)
            return getGenericEnvironmentAtReference(genericEnvironment, calleeReference);
        return getGenericEnvironmentAtRequirement(genericEnvironment, calleeReference);
    }

    /// Get the generic environment that the witness of `reference`, a reference to a
    /// requirement of an interface through a witness, gives the requirement: the
    /// table from each parameter of the interface that the requirement can name to
    /// the instruction of its argument. `genericEnvironment` is the generic
    /// environment of the code that holds the reference.
    ///
    GenericEnvironment getGenericEnvironmentAtRequirement(
        const GenericEnvironment& genericEnvironment,
        const Value* reference)
    {
        return getEnvironmentAndWitnessAtRequirement(genericEnvironment, reference).environment;
    }

    /// A generic environment that `getGenericEnvironmentAtRequirement` gives, with the
    /// instruction of the witness that the reference goes through.
    ///
    struct EnvironmentAndWitnessAtRequirement
    {
        GenericEnvironment environment;

        /// The instruction of the witness that the reference goes through. The
        /// environment holds the same instruction as the argument of the self witness
        /// parameter of the interface, and the struct holds it here as well, for the
        /// code that looks a requirement up in the witness.
        ///
        IRInst* instOfWitness = nullptr;
    };

    /// Get the generic environment that `getGenericEnvironmentAtRequirement` gives for
    /// `reference`, and the instruction of the witness that `reference` goes through.
    ///
    EnvironmentAndWitnessAtRequirement getEnvironmentAndWitnessAtRequirement(
        const GenericEnvironment& genericEnvironment,
        const Value* reference)
    {
        // A requirement of an interface can name the generic parameters of the
        // interface, its conforming type, and its self witness parameter. A reference
        // that reaches the requirement through a witness gives the first two the
        // arguments that the proposition of the witness states: the generic
        // arguments of its interface, and its conforming type. The witness itself is
        // the argument of the self witness parameter.
        //
        // The proposition of a witness parameter is stated in terms of the generic
        // parameters that the code around the reference can name. The witness can
        // also be a conformance requirement through another witness. Its proposition
        // is then stated in terms of the parameters of the interface of that
        // requirement, and the other witness gives those parameters their arguments.
        //
        // The witness that an implied witness goes through can also be a path to a
        // stated conformance of a nominal type. Its proposition is stated in terms of
        // the generic parameters that the stating declaration can name, and the path to
        // the conformance gives those their arguments.
        //
        // For a witness that goes through another witness, we need both the generic
        // environment at its requirement and its instruction. We compute the
        // environment once, here, and make the instruction from it as `lowerWitness`
        // does, so that the work for a chain of such witnesses grows with the length of
        // the chain, and does not double with each witness.
        //
        const Value* witness = getBaseOfPath(reference);
        const DeclBinding* bindingOfWitness = getBindingOfPath(witness);
        const Value* proposition = nullptr;
        GenericEnvironment environmentOfProposition = genericEnvironment;
        IRInst* instOfWitness = nullptr;
        if (bindingOfWitness->content->contentClass == DeclContentClass::Conformance)
        {
            proposition = getFact(Analysis::ConformanceTarget, bindingOfWitness).value;
            environmentOfProposition =
                getGenericEnvironmentAtReference(genericEnvironment, witness);
            instOfWitness = lowerWitness(genericEnvironment, witness);
        }
        else if (witness->valueClass == ValueClass::DynamicMemberRef)
        {
            proposition = getFact(Analysis::Signature, bindingOfWitness).value;
            const EnvironmentAndWitnessAtRequirement atRequirementOfWitness =
                getEnvironmentAndWitnessAtRequirement(genericEnvironment, witness);
            environmentOfProposition = atRequirementOfWitness.environment;
            instOfWitness = emitLookupOfWitnessThroughWitness(witness, atRequirementOfWitness);
        }
        else
        {
            proposition = getFact(Analysis::Signature, bindingOfWitness).value;
            instOfWitness = lowerWitness(genericEnvironment, witness);
        }

        const Value* interface = getInterfaceOfConformanceProposition(proposition);
        const DeclContent* interfaceContent = getContentOfPath(interface);
        EnvironmentAndWitnessAtRequirement result;
        result.environment = getGenericEnvironmentAtReference(environmentOfProposition, interface);
        result.environment.add(
            getConformingTypeParamOfInterface(interfaceContent),
            lowerType(
                environmentOfProposition,
                getConformingTypeOfConformanceProposition(proposition)));
        result.environment.add(getSelfWitnessParamOfInterface(interfaceContent), instOfWitness);
        result.instOfWitness = instOfWitness;
        return result;
    }

    /// Emit the `lookupWitness` instruction of `witness`, a reference to a conformance
    /// requirement through another witness. `atRequirement` is what
    /// `getEnvironmentAndWitnessAtRequirement` gives for `witness`.
    ///
    IRInst* emitLookupOfWitnessThroughWitness(
        const Value* witness,
        const EnvironmentAndWitnessAtRequirement& atRequirement)
    {
        // The type of the witness is the witness table type of the proposition of the
        // requirement. That proposition is stated in terms of the parameters of the
        // interface of the requirement, so we lower it in the generic environment that
        // the other witness gives the requirement.
        //
        const DeclBinding* requirement = getBindingOfPath(witness);
        const Value* propositionOfRequirement = getFact(Analysis::Signature, requirement).value;
        return m_builder.emitLookupInterfaceMethodInst(
            lowerType(atRequirement.environment, propositionOfRequirement),
            atRequirement.instOfWitness,
            getKeyOfRequirement(requirement));
    }

    /// Get the generic environment that the generic arguments of the path `reference`
    /// give: the table from each generic parameter that the path gives an argument to
    /// the instruction of that argument. `genericEnvironment` is the generic environment
    /// of the code that holds the reference.
    ///
    GenericEnvironment getGenericEnvironmentAtReference(
        const GenericEnvironment& genericEnvironment,
        const Value* reference)
    {
        GenericEnvironment result;
        for (const Value* part = reference; part; part = getBaseOfPath(part))
        {
            if (part->valueClass != ValueClass::SpecializedValue)
                continue;
            const ConstArrayView<const DeclBinding*> parameters =
                getBindingOfPath(part)->content->parameterScope->bindings;
            List<IRInst*> arguments;
            lowerGenericArguments(genericEnvironment, part, arguments);
            for (Index i = 0; i < parameters.getCount(); i++)
                result.add(parameters[i], arguments[i]);
        }
        return result;
    }

    /// Is the declaration of `binding` a member of the core module: a declaration that
    /// the core module itself holds, and no declaration deeper inside it?
    ///
    bool isMemberOfCoreModule(const DeclBinding* binding) const
    {
        const DeclBinding* coreModule = m_compileScope.coreModule;
        SLANG_ASSERT(coreModule);
        return binding->scope == coreModule->content->memberScope;
    }

    /// Is the declaration of `binding` a constructor that a struct of the core module
    /// declares?
    ///
    /// `checkCoreModule` checks that such a struct is a scalar core type, and that the
    /// constructor has one parameter.
    ///
    bool isConstructorOfScalarCoreType(const DeclBinding* binding) const
    {
        if (getLeafContent(binding)->contentClass != DeclContentClass::Constructor)
            return false;
        const DeclBinding* container = getBindingOfContainer(binding);
        return container && isMemberOfCoreModule(container);
    }

    /// Is the declaration of `binding` a function that a byte address buffer type of
    /// the core module declares?
    ///
    bool isFunctionOfByteAddressBufferType(const DeclBinding* binding) const
    {
        if (getLeafContent(binding)->contentClass != DeclContentClass::Func)
            return false;

        // Only the binding of a module has no container.
        //
        const DeclBinding* container = getBindingOfContainer(binding);
        SLANG_ASSERT(container);

        // The container of a function is no core type when it is a module, as the
        // container of a function of module scope is, or a struct, an interface or an
        // extension of a program.
        //
        CoreType coreType = CoreType::Count;
        if (!tryGetCoreTypeOfDeclaration(m_compileScope.coreModule, container, coreType))
            return false;
        return isByteAddressBufferCoreType(coreType);
    }

    /// Get the operation that the function of `binding`, a function of a byte address
    /// buffer type, stands for.
    ///
    const ByteAddressBufferOperation& getOperationOfByteAddressBufferFunction(
        const DeclBinding* binding)
    {
        const Index paramCount = getLeafContent(binding)->parameterScope->bindings.getCount();
        for (const ByteAddressBufferOperation& operation : kByteAddressBufferOperations)
        {
            if (operation.paramCount != paramCount)
                continue;
            if (binding->name == UnownedStringSlice(operation.name))
                return operation;
        }
        SLANG_UNREACHABLE(
            "a byte address buffer type declares a function that lowering has no operation for");
    }

    /// Emit the conversion of `location`, the lowered location of a call of a function
    /// of a byte address buffer type, to the `UInt` that the instruction of the call
    /// takes as its location. `location` is a value of an integer type, and the
    /// conversion is the one that `UInt(location)` makes, as the core module says of a
    /// location.
    ///
    /// Returns the converted location.
    ///
    static IRInst* emitLocationOfByteAddressBufferOperation(IRBuilder& builder, IRInst* location)
    {
        // The pass that legalizes the instruction for a target, in
        // `slang-ir-byte-address-legalize.cpp`, checks a location that is an integer
        // literal against the alignment of the instruction. A location that is an
        // integer literal therefore stays an integer literal, of the type `UInt`, and
        // does not become the cast of one.
        //
        IRType* typeOfLocation = builder.getUIntType();
        if (auto constantLocation = Slang::as<Slang::IRIntLit>(location))
            return builder.getIntValue(typeOfLocation, constantLocation->getValue());
        return builder.emitCast(typeOfLocation, location);
    }

    /// Emit the operand that states the alignment of the instruction of the call
    /// `node`, a call of a function that stands for `operation`, whose value has the IR
    /// type `valueType`. `arguments` holds the lowered arguments of the call, of which
    /// the last is the alignment for an operation whose alignment an argument gives.
    ///
    /// Returns the operand, a value of the type `UInt`. The function reports an
    /// alignment that an argument gives and that is no integer literal as not
    /// supported.
    ///
    IRInst* emitAlignmentOfByteAddressBufferOperation(
        CodeContext& code,
        const BodyNode* node,
        const ByteAddressBufferOperation& operation,
        IRType* valueType,
        const List<IRInst*>& arguments)
    {
        IRBuilder& builder = code.builder;
        switch (operation.alignment)
        {
        case AlignmentOfByteAddressBufferAccess::NotPromised:
            return builder.getIntValue(builder.getUIntType(), 0);

        // The instruction `getNaturalAlignment` gives the natural alignment of the type
        // of a value, and the IR has no instruction that gives it for a type: `alignOf`
        // takes a type, and gives the alignment that a value of the type needs, which
        // is another number. Nothing uses the value, so poison stands for it. The
        // instruction gives an `Int`, and the operand is a `UInt`.
        //
        case AlignmentOfByteAddressBufferAccess::Natural:
            {
                IRInst* valueOfType = builder.getPoison(valueType);
                IRInst* alignment = builder.emitIntrinsicInst(
                    builder.getIntType(),
                    Slang::kIROp_GetNaturalAlignment,
                    1,
                    &valueOfType);
                return builder.emitCast(builder.getUIntType(), alignment);
            }

        // The pass that legalizes the instruction for a target requires the alignment
        // to be an integer literal. The core module asks for a constant there, which
        // the checker does not check yet, and a constant that is no integer literal, as
        // a use of a `@Compile let` is none, lowers to another instruction. After the
        // report, the instruction states the alignment that promises nothing.
        //
        case AlignmentOfByteAddressBufferAccess::GivenByArgument:
            {
                IRInst* alignment = arguments.getLast();
                if (Slang::as<Slang::IRIntLit>(alignment))
                    return alignment;
                reportNotSupported(
                    "an alignment that is no integer literal, in an access to a byte address "
                    "buffer",
                    getRangeOfNode(*code.tree, node->syntaxNode));
                return builder.getIntValue(builder.getUIntType(), 0);
            }
        }
        SLANG_UNREACHABLE("a byte address buffer operation without an alignment");
    }

    /// Emit the instruction that the call `node` of `callee`, a function of a byte
    /// address buffer type, stands for. `arguments` holds the lowered arguments of the
    /// call: the buffer, and then an argument for each parameter of the function.
    /// `resultType` is the IR type of the result of the call.
    ///
    IRInst* emitByteAddressBufferOperation(
        CodeContext& code,
        const BodyNode* node,
        const DeclBinding* callee,
        IRType* resultType,
        const List<IRInst*>& arguments)
    {
        IRBuilder& builder = code.builder;
        const ByteAddressBufferOperation& operation =
            getOperationOfByteAddressBufferFunction(callee);
        SLANG_ASSERT(arguments.getCount() == operation.paramCount + 1);
        IRInst* buffer = arguments[0];
        IRInst* location = emitLocationOfByteAddressBufferOperation(builder, arguments[1]);
        switch (operation.access)
        {
        case ByteAddressBufferAccess::Load:
            {
                IRInst* operands[] = {
                    buffer,
                    location,
                    emitAlignmentOfByteAddressBufferOperation(
                        code,
                        node,
                        operation,
                        resultType,
                        arguments)};
                return builder
                    .emitIntrinsicInst(resultType, Slang::kIROp_ByteAddressBufferLoad, 3, operands);
            }

        case ByteAddressBufferAccess::Store:
            {
                IRInst* value = arguments[2];
                IRInst* alignment = emitAlignmentOfByteAddressBufferOperation(
                    code,
                    node,
                    operation,
                    value->getDataType(),
                    arguments);
                return builder.emitByteAddressBufferStore(buffer, location, alignment, value);
            }
        }
        SLANG_UNREACHABLE("a byte address buffer operation that neither loads nor stores");
    }

    /// Get the IR type that `coreType` stands for, which must be a core type without
    /// generic parameters: a scalar core type or a byte address buffer type.
    ///
    IRType* getTypeOfCoreTypeWithoutGenericParameters(CoreType coreType)
    {
        if (isScalarCoreType(coreType))
            return getTypeOfScalarCoreType(coreType);
        switch (coreType)
        {
        case CoreType::ByteAddressBuffer:
            return m_builder.getType(Slang::kIROp_HLSLByteAddressBufferType);
        case CoreType::RWByteAddressBuffer:
            return m_builder.getType(Slang::kIROp_HLSLRWByteAddressBufferType);
        default:
            break;
        }
        SLANG_UNREACHABLE("a core type that takes generic arguments");
    }

    /// Get the core type that the declaration of `binding` declares, which must be a
    /// struct of the core module.
    ///
    CoreType getCoreTypeOfDeclaration(const DeclBinding* binding) const
    {
        CoreType coreType = CoreType::Count;
        const bool isCoreType =
            tryGetCoreTypeOfDeclaration(m_compileScope.coreModule, binding, coreType);
        SLANG_ASSERT(isCoreType);
        SLANG_UNUSED(isCoreType);
        return coreType;
    }

    /// Get the generic core type that `type` is a type of. Returns false, and leaves
    /// `outCoreType` as it is, when `type` is a type of no generic core type.
    ///
    bool tryGetGenericCoreTypeOfType(const Value* type, CoreType& outCoreType) const
    {
        // A type that is of no core type, as a struct of a program is, is of no generic
        // core type.
        //
        CoreType coreType = CoreType::Count;
        if (!tryGetCoreTypeOfType(m_compileScope.coreModule, type, coreType))
            return false;

        // A scalar core type and a byte address buffer type are not generic.
        //
        if (!isGenericCoreType(coreType))
            return false;
        outCoreType = coreType;
        return true;
    }

    /// Get the basic type of the IR that the scalar core type `coreType` stands for.
    ///
    IRType* getTypeOfScalarCoreType(CoreType coreType)
    {
        return m_builder.getBasicType(getBaseTypeOfScalarCoreType(coreType));
    }

    /// Get the IR type of `type`, the generic core type `coreType` at generic
    /// arguments, in code with the generic environment `genericEnvironment`.
    ///
    IRType* lowerTypeOfGenericCoreType(
        const GenericEnvironment& genericEnvironment,
        const Value* type,
        CoreType coreType)
    {
        switch (coreType)
        {
        // The IR has types of its own for arrays and for vectors, each of which states
        // the element type and the element count: the two generic arguments of the
        // struct of the core module.
        //
        case CoreType::Array:
        case CoreType::Vector:
            {
                IRType* elementType =
                    lowerType(genericEnvironment, getElementTypeOfArrayType(type));
                IRInst* elementCount =
                    lowerCompileTimeValue(genericEnvironment, getElementCountOfArrayType(type));
                if (coreType == CoreType::Vector)
                    return m_builder.getVectorType(elementType, elementCount);
                return m_builder.getArrayTypeBase(
                    Slang::kIROp_ArrayType,
                    elementType,
                    elementCount);
            }

        // The IR type of a buffer states the element type, and then the rules by which
        // the elements are laid out in the buffer. The language has no way to state
        // such rules yet, so every buffer has the default ones.
        //
        case CoreType::RWStructuredBuffer:
        case CoreType::StructuredBuffer:
            {
                IRInst* operands[] = {
                    lowerType(genericEnvironment, getElementTypeOfStructuredBufferType(type)),
                    m_builder.getType(Slang::kIROp_DefaultBufferLayoutType)};
                const IROp op = coreType == CoreType::RWStructuredBuffer
                                    ? Slang::kIROp_HLSLRWStructuredBufferType
                                    : Slang::kIROp_HLSLStructuredBufferType;
                return m_builder.getType(op, 2, operands);
            }

        // The IR type of a constant buffer states the element type and the rules by
        // which the element is laid out, as the IR type of a buffer does.
        //
        case CoreType::ConstantBuffer:
            {
                IRInst* operands[] = {
                    lowerType(genericEnvironment, getElementTypeOfParameterGroupType(type)),
                    m_builder.getType(Slang::kIROp_DefaultBufferLayoutType)};
                return m_builder.getType(Slang::kIROp_ConstantBufferType, 2, operands);
            }

        // The IR type of a parameter block states the element type alone.
        //
        case CoreType::ParameterBlock:
            {
                IRInst* operands[] = {
                    lowerType(genericEnvironment, getElementTypeOfParameterGroupType(type))};
                return m_builder.getType(Slang::kIROp_ParameterBlockType, 1, operands);
            }

        default:
            break;
        }
        SLANG_UNREACHABLE("a core type that is no generic core type");
    }

    /// Create the struct type of the struct of `binding`, with its fields, record the
    /// instruction that a use of the struct refers to, and return that instruction.
    ///
    IRInst* createStruct(const DeclBinding* binding)
    {
        // A field has a key, which names it wherever code reaches it, and an entry of
        // the struct type, which gives the key its type. We create the keys first, so
        // that each stands in the module before the struct type that uses it. The key
        // of a field of a generic struct stands in the module as well: one key names
        // the field at any generic arguments.
        //
        const ConstArrayView<const DeclBinding*> members =
            getLeafContent(binding)->memberScope->bindings;
        for (const DeclBinding* member : members)
        {
            if (member->content->contentClass != DeclContentClass::Field)
                continue;
            const IRBuilderSourceLocRAII sourceLocScope(
                &m_builder,
                getSourceLocOfDeclaration(member));
            Slang::IRStructKey* key = m_builder.createStructKey();
            addNameHint(key, member);
            addRequestedExportDecoration(key, member);
            m_instsOfDeclarations.add(member, key);
        }

        // We record the type before we lower the types of its fields, because the type
        // of a field can name the struct: as a part of a function type, or as the whole
        // type of the field, which the checker does not report yet. Lowering then ends,
        // with a struct type that holds itself.
        //
        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));
        Slang::IRStructType* structType = generics.builder.createStructType();
        addNameHint(structType, binding);
        IRInst* instOfStruct = recordInstUnlessGenericIsRecorded(binding, generics, structType);

        for (const DeclBinding* member : members)
        {
            if (member->content->contentClass != DeclContentClass::Field)
                continue;
            const Value* typeOfField = getFact(Analysis::Signature, member).value;
            IRType* fieldType = lowerType(generics.environment, typeOfField);
            m_builder.createStructField(
                structType,
                static_cast<Slang::IRStructKey*>(m_instsOfDeclarations.getValue(member)),
                fieldType);

            // A constructor would have to store the initial value of a field, and we do
            // not lower that yet.
            //
            if (getFact(Analysis::Initializer, member).node)
                reportNotSupported("the initial value of a field", getRangeToReport(member));
        }
        endGenerics(generics, structType, nullptr);
        return instOfStruct;
    }

    /// Create the interface type of the interface of `binding`, with an entry for each
    /// requirement that we lower, record the instruction that a use of the interface
    /// refers to, and return that instruction.
    ///
    IRInst* createInterface(const DeclBinding* binding)
    {
        // A requirement has a key, which names it wherever code reaches it through a
        // witness, and an entry of the interface type, which says what a witness
        // table holds for the key. We lower each requirement that the checker judges,
        // as `doesCheckerJudgeRequirement` says, and report each other requirement.
        //
        const DeclContent* content = getLeafContent(binding);
        List<const DeclBinding*> judgedRequirements;
        for (const DeclBinding* requirement : getRequirementsOfInterface(content))
        {
            if (doesCheckerJudgeRequirement(requirement))
            {
                judgedRequirements.add(requirement);
                continue;
            }

            // The checker judges the conformance requirement of each base of an
            // interface, and judges that of a base of an associated type exactly
            // when it judges the associated type, so the report about that
            // associated type covers its bases.
            //
            const DeclContentClass requirementClass = requirement->content->contentClass;
            if (requirementClass != DeclContentClass::ConformanceRequirement)
                reportUnsupportedDeclaration(requirement);
        }

        // We record the interface type before we lower the types of its requirements,
        // because the type of a requirement can lead back to the interface. A generic
        // type that it mentions can take the witness of a conformance to the
        // interface, and a base of an associated type can name the interface itself,
        // as in `interface I { associatedtype A : I; }`.
        //
        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));
        Slang::IRInterfaceType* interfaceType = generics.builder.createInterfaceType(
            Slang::UInt(judgedRequirements.getCount()),
            nullptr);
        addNameHint(interfaceType, binding);
        IRInst* instOfInterface =
            recordInstUnlessGenericIsRecorded(binding, generics, interfaceType);

        // The entries of the interface type are its operands, and in the block of a
        // generic an operand stands before the instruction that uses it. We
        // therefore add the instructions that follow before the interface type.
        //
        generics.builder.setInsertBefore(interfaceType);

        // The type of a requirement is stated in terms of the conforming type of the
        // interface, and names an associated type of the interface through the self
        // witness of the interface. Both belong to the interface at its own generic
        // parameters, which the proposition of the self witness parameter names: the
        // interface type itself for an interface without generic parameters, and a
        // `specialize` of the generic around the interface type otherwise. In the
        // IR, the conforming type is the type `this_type` of that interface, and the
        // self witness is its `thisTypeWitness`.
        //
        const DeclBinding* selfWitnessParam = getSelfWitnessParamOfInterface(content);
        const Value* propositionOfSelfWitness =
            getFact(Analysis::Signature, selfWitnessParam).value;
        IRType* interfaceAtOwnParams = lowerType(
            generics.environment,
            getInterfaceOfConformanceProposition(propositionOfSelfWitness));
        GenericEnvironment environment = generics.environment;
        environment.add(
            getConformingTypeParamOfInterface(content),
            m_builder.getThisType(interfaceAtOwnParams));
        environment.add(
            selfWitnessParam,
            generics.builder.createThisTypeWitness(interfaceAtOwnParams));
        for (Index i = 0; i < judgedRequirements.getCount(); i++)
        {
            const DeclBinding* requirement = judgedRequirements[i];
            IRInst* key = getKeyOfRequirement(requirement);
            interfaceType->setOperand(
                Slang::UInt(i),
                generics.builder.createInterfaceRequirementEntry(
                    key,
                    getValueOfRequirementEntry(environment, requirement)));

            // The rest of the loop is about a requirement that is a function.
            //
            if (requirement->content->contentClass != DeclContentClass::Func)
                continue;

            // The passes of the IR tell a function requirement that is called on no
            // instance from one that takes an instance by a decoration on its key,
            // which we add here.
            //
            if (getInstanceSourceOfCallable(requirement) == InstanceSource::None)
                m_builder.addStaticRequirementDecoration(key);

            // The body of a function of an interface is what a conforming type gets
            // for the requirement when it has no member for it, and we do not lower
            // that yet.
            //
            if (getFact(Analysis::Body, requirement).node)
            {
                reportNotSupported(
                    "the body of a function of an interface",
                    getRangeToReport(requirement));
            }
        }
        endGenerics(generics, interfaceType, nullptr);
        return instOfInterface;
    }

    /// Get what the entry of an interface type pairs with the key of the requirement
    /// of `requirement`, a requirement that the checker judges: what a conforming
    /// type has to provide for the requirement. `environment` is the generic
    /// environment of the types of the requirements of the interface.
    ///
    /// `getValueOfWitnessTableEntry` gives what a witness table holds for the same
    /// kind of requirement.
    ///
    IRInst* getValueOfRequirementEntry(
        const GenericEnvironment& environment,
        const DeclBinding* requirement)
    {
        switch (requirement->content->contentClass)
        {
        // The entry of a conformance requirement holds the type of the witness that
        // satisfies it: the witness table type of the interface that the base names,
        // whether an interface or an associated type states the base.
        //
        case DeclContentClass::ConformanceRequirement:
            return lowerType(environment, getFact(Analysis::Signature, requirement).value);

        // The entry of an associated type holds an `associated_type` instruction. The
        // IR can state there the interfaces that a type must conform to in order to
        // satisfy the associated type. We state none, as the legacy lowering does:
        // each conformance requirement of the associated type has an entry of its
        // own.
        //
        case DeclContentClass::AssociatedType:
            return m_builder.getAssociatedType(Slang::UInt(0), nullptr);

        // The entry of a function holds the type of the function.
        //
        default:
            SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::Func);
            return lowerType(environment, getFact(Analysis::Signature, requirement).value);
        }
    }

    /// Get what the entry of a witness table pairs with the key of a requirement: what
    /// satisfies the requirement for the conformance, which is the fact with the key
    /// `keyOfSatisfaction`. `environment` is the generic environment of the
    /// conformance.
    ///
    IRInst* getValueOfWitnessTableEntry(
        const GenericEnvironment& environment,
        const AnalysisKey& keyOfSatisfaction)
    {
        const Value* satisfier = getFact(keyOfSatisfaction).value;
        switch (keyOfSatisfaction.requirement->content->contentClass)
        {
        // What satisfies a conformance requirement is a witness.
        //
        case DeclContentClass::ConformanceRequirement:
            return lowerWitness(environment, satisfier);

        // What satisfies an associated type is a type.
        //
        case DeclContentClass::AssociatedType:
            return lowerType(environment, satisfier);

        // What satisfies a requirement that is a function is a function of the stating
        // declaration or, for a conformance that an extension states, a function of the
        // extended type of the extension. The fact names the function by a path from
        // inside the stating declaration. The type of the function is stated in terms
        // of the generic parameters that the function can name, which are not those of
        // the stating declaration for a function of the extended type. The path gives
        // each of them its argument, so we lower the type in the generic environment
        // that the path gives.
        //
        default:
            {
                const DeclBinding* member = getBindingOfPath(satisfier);
                const Value* typeOfMember = getFact(Analysis::Signature, member).value;
                const GenericEnvironment environmentOfMember =
                    getGenericEnvironmentAtReference(environment, satisfier);
                return specializeForReference(
                    environment,
                    satisfier,
                    getInstOfCallable(member),
                    lowerType(environmentOfMember, typeOfMember));
            }
        }
    }

    /// Get the key of the requirement of `binding`, a function, an associated type or
    /// a conformance requirement of an interface: the instruction that names the
    /// requirement in the interface type, in each witness table of the interface, and
    /// wherever code reaches the requirement through a witness.
    ///
    IRInst* getKeyOfRequirement(const DeclBinding* binding)
    {
        // The key stands in the module, like the key of a field: one key names the
        // requirement at any generic arguments of a generic interface. We create it
        // when something first asks for it, and not with the interface type, because
        // a witness table or a call can ask for the key while the interface type is
        // still getting its entries.
        //
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;
        const IRBuilderSourceLocRAII sourceLocScope(&m_builder, getSourceLocOfDeclaration(binding));
        Slang::IRStructKey* key = m_builder.createStructKey();
        addNameHint(key, binding);

        // IR linking finds the entries of a witness table that a program uses by the
        // names that the keys of their requirements are exported under. We export each
        // such key under its link name, which no other key has.
        //
        StringBuilder linkName;
        appendLinkNameOfDeclaration(linkName, binding);
        m_builder.addExportDecoration(key, linkName.getUnownedSlice());

        m_instsOfDeclarations.add(binding, key);
        return key;
    }

    /// Get the instruction that a use of the conformance of `binding` as a witness
    /// refers to: its witness table, or the outermost of the IR generics that hold the
    /// table.
    ///
    IRInst* getInstOfConformance(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        // The proposition of the conformance names the interface and the conforming
        // type, in terms of the generic parameters that the stating declaration can
        // name. A conformance whose stating declaration can name generic parameters is
        // a witness table at each choice of generic arguments, so it lies in the same
        // IR generics as a member of the stating declaration.
        //
        const Value* proposition = getFact(Analysis::ConformanceTarget, binding).value;
        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));
        const GenericEnvironment& environment = generics.environment;

        // The witness table names the interface and the conforming type, so both have
        // their instructions before the table exists. Lowering either can lower a
        // type that takes this conformance as the witness of a constraint: in a
        // requirement of the interface, or in a function that satisfies a requirement
        // for a conformance that a generic argument of the interface takes as a
        // witness. For a conformance without generics, that use creates the witness
        // table and records it, so we look for the instruction again, and create
        // nothing more when it exists. A conformance with generics has its outermost
        // generic on record, which is all that such a use needs.
        //
        IRType* interfaceType =
            lowerType(environment, getInterfaceOfConformanceProposition(proposition));
        IRType* conformingType =
            lowerType(environment, getConformingTypeOfConformanceProposition(proposition));
        if (generics.irGenerics.getCount() == 0)
        {
            if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
                return *found;
        }
        Slang::IRWitnessTable* witnessTable =
            generics.builder.createWitnessTable(interfaceType, conformingType);

        // We record the table before we lower the members that satisfy the
        // requirements, because the type of a member can name the conformance: as the
        // witness of a constraint of a generic type that it mentions.
        //
        IRInst* instOfConformance =
            recordInstUnlessGenericIsRecorded(binding, generics, witnessTable);

        ConformanceKey statedConformance;
        statedConformance.statedConformance = binding;
        addEntriesOfWitnessTable(statedConformance, generics, witnessTable);
        endGenerics(generics, witnessTable, proposition);
        return instOfConformance;
    }

    /// Give `witnessTable` its entries, unless it has them: one for each requirement
    /// of the interface of a conformance of a nominal type, which pairs the key of the
    /// requirement with what the nominal type provides for it.
    ///
    /// `conformance` names the conformance whose table `witnessTable` is: a stated
    /// conformance of the nominal type, or an implied conformance whose implied witness
    /// a fact about such a conformance introduces. `generics` holds the IR generics of
    /// the stated conformance of the nominal type.
    ///
    void addEntriesOfWitnessTable(
        const ConformanceKey& conformance,
        GenericsOfDeclaration& generics,
        Slang::IRWitnessTable* witnessTable)
    {
        // The IR holds one witness table for an interface type and a conforming type.
        // Two conformances of one nominal type that state the same proposition, which
        // the checker does not report yet, therefore share a table when neither lies in
        // an IR generic. The first of the two to arrive here gives the table its
        // entries. The members that satisfy the requirements can differ between the
        // two, because a conformance that an extension states takes the members of the
        // extension first. The conformance that the checker takes as the witness of the
        // proposition therefore has to arrive here before the other one.
        //
        if (!m_witnessTablesWithEntries.add(witnessTable))
            return;

        // What the nominal type provides for a requirement is the fact of
        // `Satisfaction` about it, which states it in terms of the generic parameters
        // that the stating declaration can name.
        //
        List<AnalysisKey> keysOfSatisfaction;
        appendKeysOfFactsAboutConformance(m_compileScope.analyses, conformance, keysOfSatisfaction);
        for (const AnalysisKey& keyOfSatisfaction : keysOfSatisfaction)
        {
            // A fact that introduces an implied witness is about a base to which the
            // nominal type has no stated conformance, and no declaration has the
            // witness table of that implied conformance. The table of the conformance
            // that implies it holds that table for the key of the base, so we create it
            // here. Any other fact names something that has an instruction of its own.
            //
            const Value* introducedWitness =
                findImpliedWitnessThatFactIntroduces(m_compileScope.analyses, keyOfSatisfaction);
            IRInst* valueOfEntry = nullptr;
            if (introducedWitness)
            {
                ConformanceKey impliedConformance;
                impliedConformance.statedConformance = conformance.statedConformance;
                impliedConformance.impliedWitness = introducedWitness;
                valueOfEntry = createWitnessTableOfImpliedConformance(
                    impliedConformance,
                    generics,
                    witnessTable);
            }
            else
            {
                valueOfEntry = getValueOfWitnessTableEntry(generics.environment, keyOfSatisfaction);
            }
            generics.builder.createWitnessTableEntry(
                witnessTable,
                getKeyOfRequirement(keyOfSatisfaction.requirement),
                valueOfEntry);
        }
    }

    /// Create the witness table of the implied conformance `impliedConformance`, with
    /// its entries, and return it.
    ///
    /// `generics` holds the IR generics of the stated conformance of the nominal type
    /// at the root of the implied witness. `tableOfImplyingConformance` is the witness
    /// table of the conformance whose fact introduces the implied witness. The function
    /// places the new table before that table, inside the same generics, so that the
    /// new table can name the generic parameters of the stating declaration. The caller
    /// adds the entry of `tableOfImplyingConformance` that refers to the new table, and
    /// nothing else refers to it: a use of the implied witness looks the table up in
    /// `tableOfImplyingConformance`, as `lowerWitness` describes.
    ///
    IRInst* createWitnessTableOfImpliedConformance(
        const ConformanceKey& impliedConformance,
        GenericsOfDeclaration& generics,
        Slang::IRWitnessTable* tableOfImplyingConformance)
    {
        const Value* impliedWitness = impliedConformance.impliedWitness;
        SLANG_ASSERT(impliedWitness);

        // The proposition of an implied witness is the proposition of its conformance
        // requirement, which is stated in terms of the parameters of the interface of
        // the requirement. The witness that the implied witness goes through gives
        // those parameters their arguments, and the nominal type is the conforming
        // type.
        //
        const Value* propositionOfRequirement =
            getFact(Analysis::Signature, getBindingOfPath(impliedWitness)).value;
        const GenericEnvironment environmentOfProposition =
            getGenericEnvironmentAtRequirement(generics.environment, impliedWitness);
        IRType* interfaceType = lowerType(
            environmentOfProposition,
            getInterfaceOfConformanceProposition(propositionOfRequirement));
        IRType* conformingType = lowerType(
            environmentOfProposition,
            getConformingTypeOfConformanceProposition(propositionOfRequirement));

        // The IR asks that an instruction of the block of a generic stand before an
        // instruction of that block whose entry refers to it, so the new table goes
        // before the table that holds it.
        //
        IRBuilder builderBeforeImplyingTable = generics.builder;
        builderBeforeImplyingTable.setInsertBefore(tableOfImplyingConformance);
        Slang::IRWitnessTable* witnessTable =
            builderBeforeImplyingTable.createWitnessTable(interfaceType, conformingType);
        addEntriesOfWitnessTable(impliedConformance, generics, witnessTable);
        return witnessTable;
    }

    /// Get the instruction that a use of the callable of `binding` refers to: its IR
    /// function, or the outermost of the IR generics that hold the function. The first
    /// call for a callable that has a body also queues that body.
    ///
    IRInst* getInstOfCallable(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));
        IRFunc* func = generics.builder.createFunc();
        addNameHint(func, binding);
        if (const EntryPointDecorations* decorations = findDecorationsOfEntryPoint(binding))
            addDecorationsOfEntryPoint(func, *decorations);
        IRInst* instOfCallable = recordInstUnlessGenericIsRecorded(binding, generics, func);

        // The function type in the HIR has the parameters of the IR function: it takes
        // the instance as its first parameter when the function is called on one, and
        // it returns the instance when the function is a constructor.
        //
        const Value* funcType = getFact(Analysis::Signature, binding).value;
        m_builder.setDataType(func, lowerType(generics.environment, funcType));
        endGenerics(generics, func, funcType);

        if (getFact(Analysis::Body, binding).node)
        {
            QueuedCallable callable;
            callable.binding = binding;
            callable.func = func;
            callable.genericEnvironment = generics.environment;
            m_queuedCallables.add(callable);
            return instOfCallable;
        }

        // A callable without a body would be an IR function that no module defines,
        // which the back end cannot generate code for. A callable of the core module
        // has no body either. `lowerCall` emits an operation of the IR for a call of
        // one without asking for its function, so such a callable arrives here only
        // when something else refers to it, and one thing can: a conformance that an
        // extension of a byte address buffer type states, with a requirement that a
        // function of that type satisfies. We have no IR function to give the witness
        // table of such a conformance yet.
        //
        if (isFunctionOfByteAddressBufferType(binding))
        {
            reportNotSupported(
                "a function of a byte address buffer type that satisfies a requirement of an "
                "interface",
                getRangeToReport(binding));
            return instOfCallable;
        }

        // No other callable of the core module arrives here: the other callables that a
        // type of the core module declares are constructors, and the checker judges no
        // requirement that a constructor could satisfy.
        //
        SLANG_RELEASE_ASSERT(!isDeclarationOfCoreModule(binding));
        reportNotSupported("a function without a body", getRangeToReport(binding));
        return instOfCallable;
    }

    /// Is the declaration of `binding` a declaration of the core module, at any depth:
    /// a member of the core module, or a declaration that such a member holds?
    ///
    bool isDeclarationOfCoreModule(const DeclBinding* binding) const
    {
        for (const DeclBinding* declaration = binding; declaration;
             declaration = getBindingOfContainer(declaration))
        {
            if (declaration == m_compileScope.coreModule)
                return true;
        }
        return false;
    }

    /// Get the record of `m_decorationsOfEntryPoints` whose binding is `binding`, or
    /// null when no record has that binding.
    ///
    const EntryPointDecorations* findDecorationsOfEntryPoint(const DeclBinding* binding) const
    {
        for (const EntryPointDecorations& decorations : m_decorationsOfEntryPoints)
        {
            if (decorations.binding == binding)
                return &decorations;
        }
        return nullptr;
    }

    /// Give `func`, the IR function of an entry point, the decorations that
    /// `decorations` describes.
    ///
    void addDecorationsOfEntryPoint(IRFunc* func, const EntryPointDecorations& decorations)
    {
        // IR linking finds the function of an entry point by the name that the module
        // exports it under. The export decoration also keeps the function in the
        // module: the per-module IR pipeline removes a function that nothing in the
        // module uses, unless the module exports it.
        //
        SLANG_ASSERT(decorations.exportedName.getLength() != 0);
        m_builder.addExportDecoration(func, decorations.exportedName.getUnownedSlice());

        // The back end reads the stage of the entry point, and the name that it gives
        // the entry point in the generated code, from this decoration.
        //
        m_builder.addEntryPointDecoration(
            func,
            decorations.profile,
            decorations.name.getUnownedSlice(),
            decorations.moduleName.getUnownedSlice());

        // The size of a thread group is a decoration of its own, which holds one
        // integer constant for each axis.
        //
        if (decorations.hasThreadGroupSize)
        {
            IRType* intType = m_builder.getIntType();
            m_builder.addNumThreadsDecoration(
                func,
                m_builder.getIntValue(intType, decorations.threadGroupSize[0]),
                m_builder.getIntValue(intType, decorations.threadGroupSize[1]),
                m_builder.getIntValue(intType, decorations.threadGroupSize[2]));
        }
    }

    /// Get the IR global variable of the declaration of `binding`, which must be a
    /// variable with a storage rate, as `hir.md` defines one.
    ///
    /// The IR has one instruction for a variable of each of the three storage rates, a
    /// global variable, and the type of that instruction says which rate the variable
    /// has: the group-shared rate, the actual-global rate, or no rate for a per-strand
    /// variable.
    ///
    IRInst* getVariableWithStorageRate(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        const Value* typeOfVariable = getFact(Analysis::Signature, binding).value;
        const IRBuilderSourceLocRAII sourceLocScope(&m_builder, getSourceLocOfDeclaration(binding));
        Slang::IRGlobalVar* globalVar =
            m_builder.createGlobalVar(lowerType(m_emptyGenericEnvironment, typeOfVariable));
        addNameHint(globalVar, binding);
        setStorageRateOfIRGlobalVar(globalVar, getLeafContent(binding)->contentClass);
        m_instsOfDeclarations.add(binding, globalVar);

        // The initial value of an IR global variable is code of the variable itself: a
        // block that computes the value and returns it.
        //
        const BodyNode* initialValue = getFact(Analysis::Initializer, binding).node;
        if (initialValue)
        {
            CodeContext code;
            code.builder = IRBuilder(m_irModule);
            code.owner = globalVar;
            code.tree = binding->tree;
            code.builder.setInsertInto(globalVar);
            code.builder.setInsertInto(code.builder.emitBlock());
            code.builder.emitReturn(lowerExpr(code, initialValue));
        }
        return globalVar;
    }

    /// Give the type of the IR global variable `globalVar` the rate that the IR states
    /// for a variable of the class `classOfVariable`, which must be the class of a
    /// variable with a storage rate. The type of a per-strand variable gets no rate.
    ///
    void setStorageRateOfIRGlobalVar(
        Slang::IRGlobalVar* globalVar,
        DeclContentClass classOfVariable)
    {
        Slang::IRRate* rate = nullptr;
        switch (classOfVariable)
        {
        // An IR global variable whose type states no rate is storage of each strand, so
        // the type of a per-strand variable stays as the IR builder made it.
        //
        case DeclContentClass::StrandVar:
            return;

        case DeclContentClass::GroupSharedVar:
            rate = m_builder.getGroupSharedRate();
            break;

        case DeclContentClass::GlobalVar:
            rate = m_builder.getActualGlobalRate();
            break;

        default:
            SLANG_UNEXPECTED("a content class that is no class of a variable with a storage rate");
        }
        globalVar->setFullType(m_builder.getRateQualifiedType(rate, globalVar->getFullType()));
    }

    /// Get the IR global parameter of the program parameter of `binding`.
    ///
    IRInst* getProgramParam(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        const Value* typeOfParam = getFact(Analysis::Signature, binding).value;
        const IRBuilderSourceLocRAII sourceLocScope(&m_builder, getSourceLocOfDeclaration(binding));
        Slang::IRGlobalParam* globalParam =
            m_builder.createGlobalParam(lowerType(m_emptyGenericEnvironment, typeOfParam));
        addNameHint(globalParam, binding);

        // A program parameter gets its value from outside the program. Its initial
        // value would be the value that the program has when nothing gives it another
        // one, and we do not lower that yet.
        //
        if (getFact(Analysis::Initializer, binding).node)
        {
            reportNotSupported(
                "the initial value of a program parameter",
                getRangeToReport(binding));
        }

        addRequestedExportDecoration(globalParam, binding);
        m_instsOfDeclarations.add(binding, globalParam);
        return globalParam;
    }

    /// Give `inst`, the instruction of the declaration of `binding`, an export
    /// decoration with the name of the record of `m_exportsOfDeclarations` for the
    /// declaration, when the caller of `lowerModule` passed such a record.
    ///
    void addRequestedExportDecoration(IRInst* inst, const DeclBinding* binding)
    {
        for (const ExportOfDeclaration& exportOfDeclaration : m_exportsOfDeclarations)
        {
            if (exportOfDeclaration.binding != binding)
                continue;
            SLANG_ASSERT(exportOfDeclaration.exportedName.getLength() != 0);
            m_builder.addExportDecoration(inst, exportOfDeclaration.exportedName.getUnownedSlice());
            return;
        }
    }

    /// Get the instruction that a use of the compile-time constant of `binding` refers
    /// to: its IR constant, or the outermost of the IR generics that hold the constant.
    ///
    IRInst* getCompileTimeConstant(const DeclBinding* binding)
    {
        if (IRInst** found = m_instsOfDeclarations.tryGetValue(binding))
            return *found;

        // A constant that lies in a generic declaration has a value for each choice of
        // generic arguments, so its IR constant stands inside generics, as a function
        // of such a declaration does.
        //
        GenericsOfDeclaration generics;
        beginGenericsAndRecordOutermost(binding, generics);
        const Value* typeOfConstant = getFact(Analysis::Signature, binding).value;
        IRType* type = lowerType(generics.environment, typeOfConstant);
        const IRBuilderSourceLocRAII sourceLocScope(
            &generics.builder,
            getSourceLocOfDeclaration(binding));

        // A constant without an initial value gets its value from somewhere that we do
        // not know of yet. An IR constant without a value stands for it.
        //
        const BodyNode* initialValue = getFact(Analysis::Initializer, binding).node;
        IRInst* constant = nullptr;
        if (!initialValue)
        {
            reportNotSupported(
                "a compile-time constant without an initial value",
                getRangeToReport(binding));
            constant = generics.builder.emitGlobalConstant(type);
        }
        else
        {
            // The instructions that compute the value of a constant stand where the
            // constant stands: in the module, or in the block of the innermost generic.
            // No function holds them, so the code context has no owner. The value can
            // read another constant, which this function then lowers first. The checker
            // has reported constants that are defined through each other, so that
            // recursion ends.
            //
            CodeContext code;
            code.builder = generics.builder;
            code.tree = binding->tree;
            code.genericEnvironment = generics.environment;
            IRInst* value = lowerExpr(code, initialValue);
            constant = generics.builder.emitGlobalConstant(type, value);
        }
        addNameHint(constant, binding);
        IRInst* instOfConstant = recordInstUnlessGenericIsRecorded(binding, generics, constant);
        endGenerics(generics, constant, typeOfConstant);
        return instOfConstant;
    }

    /// Lower the body of `callable` into its IR function.
    ///
    void lowerBodyOfCallable(const QueuedCallable& callable)
    {
        const DeclBinding* binding = callable.binding;
        IRFunc* func = callable.func;
        const DeclContent* content = getLeafContent(binding);
        const Value* funcType = getFact(Analysis::Signature, binding).value;
        const InstanceSource instanceSource = getInstanceSourceOfCallable(binding);

        CodeContext code;
        code.builder = IRBuilder(m_irModule);
        code.owner = func;
        code.tree = binding->tree;
        code.genericEnvironment = callable.genericEnvironment;
        code.isBodyOfConstructor = instanceSource == InstanceSource::Result;
        code.builder.setInsertInto(func);
        code.builder.setInsertInto(code.builder.emitBlock());

        // The parameters of the IR function are the parameters of its first block, in
        // the order of its function type: the instance first, when the function is
        // called on one. That parameter is the value of the instance for a function
        // that only reads the instance, and the address of the place of the instance
        // for a function that changes it.
        //
        if (instanceSource == InstanceSource::Receiver)
        {
            const Value* typeOfInstance = getTypeOfInstanceParamOfFuncType(funcType, binding);
            const PassingMode modeOfInstance = getPassingModeOfInstanceOfFunction(binding);
            IRInst* instance = code.builder.emitParam(
                lowerTypeOfParam(code.genericEnvironment, typeOfInstance, modeOfInstance));
            code.builder.addNameHintDecoration(instance, UnownedStringSlice("this"));
            code.instance.inst = instance;
            code.instance.isAddress = modeOfInstance != PassingMode::In;
        }

        // A parameter of the mode `in` is the value of its argument. A parameter of any
        // other mode is an address: of the place that the caller passes, for `out`,
        // `inout` and `ref`, and of a copy of the argument, for `borrow`.
        //
        const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, binding);
        const ConstArrayView<const DeclBinding*> paramBindings = content->parameterScope->bindings;
        SLANG_ASSERT(params.getCount() == paramBindings.getCount());
        for (Index i = 0; i < params.getCount(); i++)
        {
            const PassingMode passingMode = getPassingModeOfFuncTypeParam(params[i]);
            const IRBuilderSourceLocRAII sourceLocScope(
                &code.builder,
                getSourceLocOfDeclaration(paramBindings[i]));
            IRInst* param = code.builder.emitParam(lowerTypeOfParam(
                code.genericEnvironment,
                getTypeOfFuncTypeParam(params[i]),
                passingMode));
            addNameHint(param, paramBindings[i]);

            // A call passes the default value of a parameter that it has no argument
            // for, and a program has no call of an entry point. The default value of a
            // parameter of an entry point would be the value that the parameter has
            // when nothing outside the program gives it one, and we do not lower that
            // yet.
            //
            const bool isEntryPoint = content->contentClass == DeclContentClass::EntryPoint;
            if (isEntryPoint && getFact(Analysis::Initializer, paramBindings[i]).node)
            {
                reportNotSupported(
                    "the default value of a parameter of an entry point",
                    getRangeToReport(paramBindings[i]));
            }

            LoweredPlace place;
            place.inst = param;
            place.isAddress = passingMode != PassingMode::In;
            code.variables.add(paramBindings[i], place);
        }

        // A constructor has the instance that it fills in as a variable of its own,
        // which it returns when it ends.
        //
        if (code.isBodyOfConstructor)
        {
            IRInst* instance = code.builder.emitVar(
                lowerType(code.genericEnvironment, getResultTypeOfFuncType(funcType)));
            code.builder.addNameHintDecoration(instance, UnownedStringSlice("this"));
            code.instance.inst = instance;
            code.instance.isAddress = true;
        }

        lowerStatement(code, getFact(Analysis::Body, binding).node);

        // Control that reaches the end of the body returns. A function that returns a
        // value has nothing to return there, which the IR marks as a missing return,
        // because the checker does not yet require every path to return.
        //
        if (!isBlockOpen(code))
            return;
        if (code.isBodyOfConstructor)
            code.builder.emitReturn(code.builder.emitLoad(code.instance.inst));
        else if (getResultTypeOfFuncType(funcType) == m_compileScope.values.getUnitType())
            code.builder.emitReturn();
        else
            code.builder.emitMissingReturn();
    }

    //
    // ## Types
    //

    /// Get the IR type of `type`, in code with the generic environment
    /// `genericEnvironment`. `type` is one of three kinds of value: a type, a
    /// reference to an interface, or the proposition that a witness proves.
    ///
    IRType* lowerType(const GenericEnvironment& genericEnvironment, const Value* type)
    {
        switch (type->valueClass)
        {
        // The tuple type without elements is the result type of a function that
        // returns nothing, which is `void` in the IR.
        //
        case ValueClass::TupleType:
            {
                const ConstArrayView<const Value*> elements = getElementsOfTupleType(type);
                if (elements.getCount() == 0)
                    return m_builder.getVoidType();
                List<IRType*> elementTypes;
                for (const Value* element : elements)
                    elementTypes.add(lowerType(genericEnvironment, element));
                return m_builder.getTupleType(elementTypes);
            }

        case ValueClass::FuncType:
            {
                List<IRType*> paramTypes;
                for (const Value* param : getParamsOfFuncType(type))
                {
                    paramTypes.add(lowerTypeOfParam(
                        genericEnvironment,
                        getTypeOfFuncTypeParam(param),
                        getPassingModeOfFuncTypeParam(param)));
                }
                IRType* resultType = lowerType(genericEnvironment, getResultTypeOfFuncType(type));

                // The type of a function that throws states its error type as an
                // attribute of the function type.
                //
                const Value* errorType = getErrorTypeOfFuncType(type);
                if (!errorType)
                    return m_builder.getFuncType(paramTypes, resultType);
                IRInst* operandsOfAttribute[] = {lowerType(genericEnvironment, errorType)};
                Slang::IRAttr* throwTypeAttribute =
                    m_builder.getAttr(Slang::kIROp_FuncThrowTypeAttr, 1, operandsOfAttribute);
                return m_builder.getFuncType(
                    Slang::UInt(paramTypes.getCount()),
                    paramTypes.getBuffer(),
                    resultType,
                    throwTypeAttribute);
            }

        case ValueClass::DirectDeclRef:
        case ValueClass::StaticMemberRef:
        case ValueClass::SpecializedValue:
            return lowerTypeOfPath(genericEnvironment, type);

        // A requirement through a witness is an associated type here, because the
        // value is a type. The type is what the witness table of the witness holds
        // for the key of the associated type.
        //
        case ValueClass::DynamicMemberRef:
            return static_cast<IRType*>(m_builder.emitLookupInterfaceMethodInst(
                m_builder.getTypeKind(),
                lowerWitness(genericEnvironment, getBaseOfPath(type)),
                getKeyOfRequirement(getBindingOfPath(type))));

        // A conformance proposition is the classifier of a witness. A witness is a
        // witness table of the interface of the proposition in the IR, whatever the
        // conforming type is.
        //
        case ValueClass::ConformanceProposition:
            return m_builder.getWitnessTableType(
                lowerType(genericEnvironment, getInterfaceOfConformanceProposition(type)));

        default:
            break;
        }
        SLANG_UNREACHABLE("a value that is no type of a module without errors");
    }

    /// Get the IR type of the type or of the interface that the path `path` refers to,
    /// in code with the generic environment `genericEnvironment`.
    ///
    IRType* lowerTypeOfPath(const GenericEnvironment& genericEnvironment, const Value* path)
    {
        // A generic type parameter is the instruction that the generic environment
        // gives for it, and so is the conforming type of an interface.
        //
        const DeclBinding* binding = getBindingOfPath(path);
        const DeclContentClass contentClass = getContentOfPath(path)->contentClass;
        if (contentClass == DeclContentClass::GenericTypeParam ||
            contentClass == DeclContentClass::ConformingTypeParam)
            return static_cast<IRType*>(genericEnvironment.getValue(binding));

        // A type of a generic core type is a type that the IR has a type of its own
        // for.
        //
        CoreType coreType = CoreType::Count;
        if (tryGetGenericCoreTypeOfType(path, coreType))
            return lowerTypeOfGenericCoreType(genericEnvironment, path, coreType);

        // Any other path refers to the type or to the interface that a declaration
        // declares, at the generic arguments of the path. `getInstOfTypeDeclaration`
        // gives the stand-in for a declaration that we cannot lower.
        //
        IRInst* outermostInst = getInstOfTypeDeclaration(binding);
        return static_cast<IRType*>(specializeForReference(
            genericEnvironment,
            path,
            outermostInst,
            m_builder.getTypeKind()));
    }

    /// Get the IR type of a parameter of the type `type` with the passing mode
    /// `passingMode`, in code with the generic environment `genericEnvironment`.
    ///
    IRType* lowerTypeOfParam(
        const GenericEnvironment& genericEnvironment,
        const Value* type,
        PassingMode passingMode)
    {
        // A parameter of any mode but `in` is a pointer to the place of its argument,
        // and the class of the pointer type says what the callee may do with the place.
        //
        IRType* valueType = lowerType(genericEnvironment, type);
        switch (passingMode)
        {
        case PassingMode::In:
            return valueType;
        case PassingMode::Out:
            return m_builder.getOutParamType(valueType);
        case PassingMode::InOut:
            return m_builder.getBorrowInOutParamType(valueType);
        case PassingMode::Ref:
            return m_builder.getRefParamType(valueType, Slang::AddressSpace::Generic);
        case PassingMode::Borrow:
            return m_builder.getBorrowInParamType(valueType, Slang::AddressSpace::Generic);
        }
        SLANG_UNREACHABLE("a parameter has no passing mode");
    }

    //
    // ## Statements
    //

    /// Lower the statement `node`, at the end of the code of `code`.
    ///
    void lowerStatement(CodeContext& code, const BodyNode* node)
    {
        // A statement after a jump can never run, and its instructions still need a
        // block to stand in, which nothing jumps to.
        //
        if (!isBlockOpen(code))
            startBlock(code, code.builder.createBlock());

        IRBuilder& builder = code.builder;
        const IRBuilderSourceLocRAII sourceLocScope(&builder, getSourceLocOfNode(code, node));
        const ConstArrayView<const BodyNode*> children = node->children;
        switch (node->nodeClass)
        {
        case BodyNodeClass::BlockStmt:
            lowerBlockStmt(code, node);
            return;

        // A variable that the program can change is storage, which holds its initial
        // value first.
        //
        case BodyNodeClass::LocalVar:
            {
                IRInst* var = builder.emitVar(lowerType(code.genericEnvironment, node->classifier));
                addNameHint(var, node->binding);
                if (children.getCount() != 0)
                    builder.emitStore(var, lowerExpr(code, children[0]));

                LoweredPlace place;
                place.inst = var;
                place.isAddress = true;
                code.variables.add(node->binding, place);
                return;
            }

        // A variable that the program cannot change is its initial value. Without one
        // it holds nothing that a program may rely on, which the IR calls poison.
        //
        case BodyNodeClass::LocalLet:
            {
                LoweredPlace place;
                if (children.getCount() != 0)
                    place.inst = lowerExpr(code, children[0]);
                else
                    place.inst =
                        builder.getPoison(lowerType(code.genericEnvironment, node->classifier));
                code.variables.add(node->binding, place);
                return;
            }

        // The checker has shown that the target allows writing, and only a place with
        // an address does.
        //
        case BodyNodeClass::Write:
            {
                const LoweredPlace target = lowerPlace(code, children[0]);
                SLANG_ASSERT(target.isAddress);
                builder.emitStore(target.inst, lowerExpr(code, children[1]));
                return;
            }

        case BodyNodeClass::ExprStmt:
            lowerExpr(code, children[0]);
            return;

        case BodyNodeClass::If:
            lowerIf(code, node);
            return;

        case BodyNodeClass::While:
            lowerWhile(code, node);
            return;

        case BodyNodeClass::DoWhile:
            lowerDoWhile(code, node);
            return;

        case BodyNodeClass::For:
            lowerFor(code, node);
            return;

        case BodyNodeClass::ForIn:
            lowerForIn(code, node);
            return;

        case BodyNodeClass::Switch:
            lowerSwitch(code, node);
            return;

        // A constructor returns the instance that it has filled in, wherever it
        // returns. The value that its `return` states is the unit value, which the
        // checker has shown, and we lower it only for what computing it does.
        //
        case BodyNodeClass::Return:
            if (code.isBodyOfConstructor)
            {
                // The pass that replaces a `defer` instruction puts the deferred
                // statements that are pending at a `return` directly before that
                // instruction, and so after the `load` of the instance. The constructor
                // would return the instance without what those statements do to it,
                // where control that reaches the end of the body returns the instance
                // with it. We report such a `return` until the two agree.
                //
                if (code.countOfPendingDefers != 0)
                {
                    reportNotSupported(
                        "a `return` in a constructor after a `defer` statement of a scope "
                        "around it",
                        getRangeOfNode(*code.tree, node->syntaxNode));
                }
                if (children.getCount() != 0)
                    lowerExpr(code, children[0]);
                builder.emitReturn(builder.emitLoad(code.instance.inst));
            }
            else if (children.getCount() != 0)
            {
                builder.emitReturn(lowerExpr(code, children[0]));
            }
            else
            {
                builder.emitReturn();
            }
            return;

        case BodyNodeClass::Break:
            builder.emitBranch(code.blocksOfJumps.getValue(node->target).breakBlock);
            return;

        case BodyNodeClass::Continue:
            builder.emitBranch(code.blocksOfJumps.getValue(node->target).continueBlock);
            return;

        // The `discard` instruction of the IR is no terminator, so the block goes on
        // after it, with the instructions of the statements that follow.
        //
        case BodyNodeClass::Discard:
            builder.emitDiscard();
            return;

        case BodyNodeClass::Defer:
            lowerDefer(code, node);
            return;

        case BodyNodeClass::Throw:
            {
                IRInst* thrownError = lowerExpr(code, children[0]);
                emitJumpToClauseOrThrow(code, children[0]->classifier, thrownError);
                return;
            }

        case BodyNodeClass::DoCatch:
            lowerDoCatch(code, node);
            return;

        default:
            break;
        }
        SLANG_UNREACHABLE("a statement that a module without errors does not hold");
    }

    /// Send the thrown error `thrownError`, of the type `typeOfThrownError`, on, as
    /// `lowering.md` defines the term: end the current block of `code` with a jump to
    /// the block of the `CatchClause` that takes the thrown error, or with a `throw`
    /// instruction when no clause around the statement that lowering is at takes it.
    ///
    void emitJumpToClauseOrThrow(
        CodeContext& code,
        const Value* typeOfThrownError,
        IRInst* thrownError)
    {
        // The clause that the thrown error goes to is the last clause of the list
        // that takes it. The block of a clause for the thrown errors of one type takes
        // the thrown error as its parameter, and the block of a clause for the thrown
        // errors of every type takes nothing.
        //
        // The list also holds the clauses around a `Defer` whose deferred statement
        // lowering is in, and a thrown error cannot leave a deferred statement. We
        // search those clauses all the same, because the search never reaches them:
        // the checker has shown that a clause beneath the `Defer` takes each thrown
        // error that arises there, and such a clause stands after them in the list.
        //
        IRBuilder& builder = code.builder;
        for (Index i = code.catchClausesAround.getCount() - 1; i >= 0; i--)
        {
            const BlockOfCatchClause& clause = code.catchClausesAround[i];
            if (!clause.typeOfThrownErrors)
            {
                builder.emitBranch(clause.block);
                return;
            }
            if (clause.typeOfThrownErrors == typeOfThrownError)
            {
                builder.emitBranch(clause.block, 1, &thrownError);
                return;
            }
        }

        // A thrown error that no clause takes leaves the function, which throws it.
        // The `throw` instruction requires that the function type states the type of
        // the thrown error as its error type, and the checker has shown that it does.
        //
        builder.emitThrow(thrownError);
    }

    /// Lower the `DoCatch` statement `node`.
    ///
    void lowerDoCatch(CodeContext& code, const BodyNode* node)
    {
        // Control leaves the first statement of the `DoCatch` in two ways that are
        // jumps forward: a thrown error jumps to the block of the clause that takes
        // it, and control that reaches the end of the statement jumps past the
        // clauses, as control that reaches the end of a clause does. A back end for a
        // target with structured control flow needs each such jump to be one that
        // leaves a loop. We therefore give the statement the form of loops that each
        // run once, as the lowering of the legacy front end does for its `catch`
        // statement: a loop for each clause, which a jump to that clause leaves, and
        // a loop around them all, which a jump past the clauses leaves. For two
        // clauses, the form is the following:
        //
        //     whole: for (;;)
        //     {
        //         catch2: for (;;)
        //         {
        //             catch1: for (;;)
        //             {
        //                 <the first statement of the `DoCatch`, in which a jump to
        //                  the first clause is `break catch1`, and a jump to the
        //                  second clause is `break catch2`>
        //                 break whole;
        //             }
        //             <the statement of the first clause>
        //             break whole;
        //         }
        //         <the statement of the second clause>
        //         break whole;
        //     }
        //
        IRBuilder& builder = code.builder;
        const ConstArrayView<const BodyNode*> children = node->children;
        const Index clauseCount = children.getCount() - 1;

        IRBlock* afterBlock = builder.createBlock();
        IRBlock* headOfWhole = builder.createBlock();
        builder.emitLoop(headOfWhole, afterBlock, headOfWhole);
        startBlock(code, headOfWhole);

        // The loop of the last clause is the outermost of the loops of the clauses.
        // We add the clauses to the code context in that order, the last clause
        // first, which is the order that `emitJumpToClauseOrThrow` needs.
        //
        List<IRBlock*> blocksOfClauses;
        for (Index i = 0; i < clauseCount; i++)
            blocksOfClauses.add(builder.createBlock());
        const Index countOfClausesOutside = code.catchClausesAround.getCount();
        for (Index i = clauseCount - 1; i >= 0; i--)
        {
            IRBlock* headOfLoop = builder.createBlock();
            builder.emitLoop(headOfLoop, blocksOfClauses[i], headOfLoop);
            startBlock(code, headOfLoop);

            BlockOfCatchClause clause;
            clause.typeOfThrownErrors = children[i + 1]->classifier;
            clause.block = blocksOfClauses[i];
            code.catchClausesAround.add(clause);
        }

        // The clauses take the thrown errors of the first statement alone, so they
        // leave the code context before we lower the statement of a clause.
        //
        lowerStatementAsScope(code, children[0], afterBlock);
        code.catchClausesAround.setCount(countOfClausesOutside);

        for (Index i = 0; i < clauseCount; i++)
        {
            // The variable of a clause is the parameter of the block of the clause,
            // which holds the thrown error that a jump to the block passes.
            //
            const BodyNode* clause = children[i + 1];
            startBlock(code, blocksOfClauses[i]);
            if (clause->binding)
            {
                LoweredPlace place;
                place.inst =
                    builder.emitParam(lowerType(code.genericEnvironment, clause->classifier));
                addNameHint(place.inst, clause->binding);
                code.variables.add(clause->binding, place);
            }
            lowerStatementAsScope(code, clause->children[0], afterBlock);
        }
        startBlock(code, afterBlock);
    }

    /// Lower the `BlockStmt` statement `node`.
    ///
    void lowerBlockStmt(CodeContext& code, const BodyNode* node)
    {
        // A `BlockStmt` is the scope of the statements that it holds. A `Defer` among
        // them needs the block at the end of that scope, and creates it. We end the
        // scope with that block when there is one, so that control that reaches the
        // end of the statements passes through it. A `Defer` among them is pending
        // until the scope ends.
        //
        IRBlock* endBlockOfOuterScope = code.endBlockOfScope;
        const Index countOfPendingDefersOutside = code.countOfPendingDefers;
        code.endBlockOfScope = nullptr;
        for (const BodyNode* child : node->children)
            lowerStatement(code, child);
        if (code.endBlockOfScope)
        {
            jumpIfBlockIsOpen(code, code.endBlockOfScope);
            startBlock(code, code.endBlockOfScope);
        }
        code.endBlockOfScope = endBlockOfOuterScope;
        code.countOfPendingDefers = countOfPendingDefersOutside;
    }

    /// Lower `node`, a statement that is a scope by itself: a branch of an `If`, the
    /// statement that a loop repeats, the first statement of a `DoCatch`, the statement
    /// of a `CatchClause`, or the deferred statement of a `Defer`. Control that reaches
    /// the end of the statement goes on in `endBlock`, which the caller starts.
    ///
    void lowerStatementAsScope(CodeContext& code, const BodyNode* node, IRBlock* endBlock)
    {
        IRBlock* endBlockOfOuterScope = code.endBlockOfScope;
        const Index countOfPendingDefersOutside = code.countOfPendingDefers;
        code.endBlockOfScope = endBlock;
        lowerStatement(code, node);
        jumpIfBlockIsOpen(code, endBlock);
        code.endBlockOfScope = endBlockOfOuterScope;
        code.countOfPendingDefers = countOfPendingDefersOutside;
    }

    /// Lower the `Defer` statement `node`.
    ///
    void lowerDefer(CodeContext& code, const BodyNode* node)
    {
        // The IR has a `defer` instruction, which ends a block and names three blocks:
        // the block in which the deferred statement begins, the block in which the
        // code after the `Defer` goes on, and the block at the end of the scope of the
        // `Defer`. The pass `lowerDefer` of the IR, in
        // `source/slang/ir-passes/slang-ir-lower-defer.cpp`, replaces the instruction:
        // it finds, from the third block, where control leaves the scope, and copies
        // the deferred statement to each of those places.
        //
        IRBuilder& builder = code.builder;
        IRBlock* deferredBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();
        if (!code.endBlockOfScope)
            code.endBlockOfScope = builder.createBlock();
        builder.emitDefer(deferredBlock, afterBlock, code.endBlockOfScope);

        // The deferred statement is a scope by itself, which ends where the code after
        // the `Defer` goes on. The `Defer` is pending for that code.
        //
        startBlock(code, deferredBlock);
        lowerStatementAsScope(code, node->children[0], afterBlock);
        startBlock(code, afterBlock);
        code.countOfPendingDefers++;
    }

    /// Lower the `If` statement `node`.
    ///
    void lowerIf(CodeContext& code, const BodyNode* node)
    {
        // The statement ends the current block with a branch on its condition. Each
        // of its statements gets a block of its own, and control meets again in the
        // block after the statement, which the branch names as its merge point.
        //
        IRBuilder& builder = code.builder;
        const ConstArrayView<const BodyNode*> children = node->children;
        IRInst* condition = lowerExpr(code, children[0]);
        IRBlock* thenBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();
        if (children.getCount() == 3)
        {
            IRBlock* elseBlock = builder.createBlock();
            builder.emitIfElse(condition, thenBlock, elseBlock, afterBlock);
            startBlock(code, thenBlock);
            lowerStatementAsScope(code, children[1], afterBlock);
            startBlock(code, elseBlock);
            lowerStatementAsScope(code, children[2], afterBlock);
        }
        else
        {
            builder.emitIf(condition, thenBlock, afterBlock);
            startBlock(code, thenBlock);
            lowerStatementAsScope(code, children[1], afterBlock);
        }
        startBlock(code, afterBlock);
    }

    /// Lower the `While` statement `node`.
    ///
    void lowerWhile(CodeContext& code, const BodyNode* node)
    {
        // A loop has three blocks: the head, in which the computation of the condition
        // begins each time around, the body, and the block after the loop. A `continue`
        // jumps to the head, and a `break` to the block after the loop. A condition that
        // branches, as one with `&&` does, ends the head, and the loop then tests the
        // result of the condition in the block that the condition ends in.
        //
        IRBuilder& builder = code.builder;
        IRBlock* headBlock = builder.createBlock();
        IRBlock* bodyBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();

        BlocksOfJumps blocksOfJumps;
        blocksOfJumps.breakBlock = afterBlock;
        blocksOfJumps.continueBlock = headBlock;
        code.blocksOfJumps.add(node, blocksOfJumps);

        builder.emitLoop(headBlock, afterBlock, headBlock);
        startBlock(code, headBlock);
        IRInst* condition = lowerExpr(code, node->children[0]);
        builder.emitLoopTest(condition, bodyBlock, afterBlock);

        startBlock(code, bodyBlock);
        lowerStatementAsScope(code, node->children[1], headBlock);
        startBlock(code, afterBlock);
    }

    /// Lower the `DoWhile` statement `node`.
    ///
    void lowerDoWhile(CodeContext& code, const BodyNode* node)
    {
        // The loop runs its body before it tests its condition, so the body is the
        // head of the loop, and the computation of the condition begins in a block of
        // its own after the body. A `continue` jumps to that block, and a `break` to the
        // block after the loop.
        //
        IRBuilder& builder = code.builder;
        IRBlock* bodyBlock = builder.createBlock();
        IRBlock* testBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();

        BlocksOfJumps blocksOfJumps;
        blocksOfJumps.breakBlock = afterBlock;
        blocksOfJumps.continueBlock = testBlock;
        code.blocksOfJumps.add(node, blocksOfJumps);

        builder.emitLoop(bodyBlock, afterBlock, testBlock);
        startBlock(code, bodyBlock);
        lowerStatementAsScope(code, node->children[1], testBlock);

        // The test leaves the loop when the condition does not hold, and otherwise
        // repeats the body. A conditional branch of the IR names the block in which
        // control goes on after it. The head of the loop cannot be that block, because
        // control has passed it before the branch, so the way back to the head goes
        // through a block of its own. The branch tests the opposite of the condition,
        // and leaves the loop when that holds, as `if (!condition) break;` at the end
        // of the body would. That is the form that the lowering of the legacy front end
        // gives the statement, so the passes after lowering are known to handle it.
        //
        startBlock(code, testBlock);
        IRInst* condition = lowerExpr(code, node->children[0]);
        IRInst* isLoopDone = builder.emitNot(builder.getBoolType(), condition);
        IRBlock* repeatBlock = builder.createBlock();
        builder.emitIfElse(isLoopDone, afterBlock, repeatBlock, repeatBlock);
        startBlock(code, repeatBlock);
        builder.emitBranch(bodyBlock);
        startBlock(code, afterBlock);
    }

    /// Lower the `For` statement `node`.
    ///
    void lowerFor(CodeContext& code, const BodyNode* node)
    {
        // A `For` has the three blocks of a `While` and a fourth, which runs the step
        // and then jumps to the head. The end of the body and a `continue` both jump
        // to that block, so that the step runs before the loop tests its condition
        // again.
        //
        IRBuilder& builder = code.builder;
        const ConstArrayView<const BodyNode*> children = node->children;
        IRBlock* headBlock = builder.createBlock();
        IRBlock* bodyBlock = builder.createBlock();
        IRBlock* stepBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();

        BlocksOfJumps blocksOfJumps;
        blocksOfJumps.breakBlock = afterBlock;
        blocksOfJumps.continueBlock = stepBlock;
        code.blocksOfJumps.add(node, blocksOfJumps);

        builder.emitLoop(headBlock, afterBlock, stepBlock);
        startBlock(code, headBlock);
        IRInst* condition = lowerExpr(code, children[0]);
        builder.emitLoopTest(condition, bodyBlock, afterBlock);

        startBlock(code, bodyBlock);
        lowerStatementAsScope(code, children[1], stepBlock);

        // The step can start blocks of its own, as a step with a conditional does.
        // Control goes on to the head from the block that the step ends in, unless the
        // step is a statement that jumps.
        //
        startBlock(code, stepBlock);
        if (children.getCount() == 3)
            lowerStatement(code, children[2]);
        jumpIfBlockIsOpen(code, headBlock);
        startBlock(code, afterBlock);
    }

    /// Lower the `ForIn` statement `node`.
    ///
    void lowerForIn(CodeContext& code, const BodyNode* node)
    {
        // The statement visits the elements of an array in the order of their
        // indices. We compute the array once, before the loop, and count the index of
        // the element at hand in a variable of the IR, which no declaration of the
        // program stands for.
        //
        IRBuilder& builder = code.builder;
        const ConstArrayView<const BodyNode*> children = node->children;
        const Value* arrayType = children[0]->classifier;
        IRInst* array = lowerExpr(code, children[0]);
        IRInst* elementCount =
            lowerCompileTimeValue(code.genericEnvironment, getElementCountOfArrayType(arrayType));
        IRType* indexType = builder.getIntType();
        IRInst* indexVar = builder.emitVar(indexType);
        builder.emitStore(indexVar, builder.getIntValue(indexType, 0));

        // The loop has the four blocks of a `For`. The head tests whether the index
        // is less than the element count, and the step adds one to the index. The
        // end of the body and a `continue` both jump to the step, and a `break` jumps
        // to the block after the loop.
        //
        IRBlock* headBlock = builder.createBlock();
        IRBlock* bodyBlock = builder.createBlock();
        IRBlock* stepBlock = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();

        BlocksOfJumps blocksOfJumps;
        blocksOfJumps.breakBlock = afterBlock;
        blocksOfJumps.continueBlock = stepBlock;
        code.blocksOfJumps.add(node, blocksOfJumps);

        builder.emitLoop(headBlock, afterBlock, stepBlock);
        startBlock(code, headBlock);
        IRInst* operandsOfTest[] = {builder.emitLoad(indexVar), elementCount};
        IRInst* isIndexBeforeEnd =
            builder.emitIntrinsicInst(builder.getBoolType(), Slang::kIROp_Less, 2, operandsOfTest);
        builder.emitLoopTest(isIndexBeforeEnd, bodyBlock, afterBlock);

        // The program cannot change the variable of the statement, so the variable is
        // the value of the element at the index, as a `LocalLet` is its initial
        // value.
        //
        startBlock(code, bodyBlock);
        LoweredPlace element;
        element.inst = builder.emitElementExtract(
            lowerType(code.genericEnvironment, node->classifier),
            array,
            builder.emitLoad(indexVar));
        code.variables.add(node->binding, element);
        lowerStatementAsScope(code, children[1], stepBlock);

        startBlock(code, stepBlock);
        IRInst* operandsOfStep[] = {builder.emitLoad(indexVar), builder.getIntValue(indexType, 1)};
        IRInst* nextIndex =
            builder.emitIntrinsicInst(indexType, Slang::kIROp_Add, 2, operandsOfStep);
        builder.emitStore(indexVar, nextIndex);
        builder.emitBranch(headBlock);
        startBlock(code, afterBlock);
    }

    /// Lower the `Switch` statement `node`.
    ///
    void lowerSwitch(CodeContext& code, const BodyNode* node)
    {
        // The IR has a `switch` instruction, which ends a block: it jumps to the block
        // of the case that states the value of the subject, and to a default block
        // when no case states it.
        //
        IRBuilder& builder = code.builder;
        const ConstArrayView<const BodyNode*> children = node->children;
        IRInst* subject = lowerExpr(code, children[0]);

        // A `Switch` without cases runs nothing but the computation of its subject.
        //
        const Index caseCount = children.getCount() - 1;
        if (caseCount == 0)
            return;

        // The instruction compares integers, so we turn a subject of an enum into the
        // number of its case, which is how `lowerValueOfSwitchCase` lowers the values
        // of the cases as well. We ask the HIR whether the subject is of an enum,
        // because the IR type of a value of a generic enum is a `specialize`
        // instruction, and no enum type.
        //
        if (isEnumType(children[0]->classifier))
        {
            subject = builder.emitIntrinsicInst(
                builder.getIntType(),
                Slang::kIROp_CastEnumToInt,
                1,
                &subject);
        }

        // A `break` in a case jumps to the block after the statement.
        //
        IRBlock* afterBlock = builder.createBlock();
        BlocksOfJumps blocksOfJumps;
        blocksOfJumps.breakBlock = afterBlock;
        code.blocksOfJumps.add(node, blocksOfJumps);

        // Each case has a block for its statements. The instruction holds each value
        // of a case, followed by the block of that case. The case without a value is
        // the default one, and a `Switch` without such a case goes on after the
        // statement when no case states the value of the subject.
        //
        List<IRBlock*> blocksOfCases;
        List<IRInst*> valuesAndBlocks;
        IRBlock* defaultBlock = afterBlock;
        for (Index i = 0; i < caseCount; i++)
        {
            const ConstArrayView<const BodyNode*> partsOfCase = children[i + 1]->children;
            const Index valueCount = partsOfCase.getCount() - 1;
            IRBlock* blockOfCase = builder.createBlock();
            blocksOfCases.add(blockOfCase);
            if (valueCount == 0)
                defaultBlock = blockOfCase;
            for (Index j = 0; j < valueCount; j++)
            {
                valuesAndBlocks.add(lowerValueOfSwitchCase(partsOfCase[j]));
                valuesAndBlocks.add(blockOfCase);
            }
        }
        builder.emitSwitch(
            subject,
            afterBlock,
            defaultBlock,
            Slang::UInt(valuesAndBlocks.getCount()),
            valuesAndBlocks.getBuffer());

        // The last node of a case is the block of its statements. The language does
        // not allow a case whose statements can reach their end, and the checker does
        // not report one yet. Until it does, control that reaches the end of a case
        // leaves the `Switch`, and never goes on to the next case.
        //
        for (Index i = 0; i < caseCount; i++)
        {
            const ConstArrayView<const BodyNode*> partsOfCase = children[i + 1]->children;
            startBlock(code, blocksOfCases[i]);
            lowerStatement(code, partsOfCase[partsOfCase.getCount() - 1]);
            jumpIfBlockIsOpen(code, afterBlock);
        }
        startBlock(code, afterBlock);
    }

    /// Is the type `type` an enum, with or without generic arguments?
    ///
    static bool isEnumType(const Value* type) { return EnumDeclContent::contains(type); }

    /// Get the integer of the IR that stands for the constant of `valueNode`, a value
    /// of a `SwitchCase`: the constant of an integer type itself, or the number of the
    /// cases that stand before an enum case in its enum, which is the number that
    /// `lowerEnumCase` gives the case, as an integer of the type `Int`.
    ///
    IRInst* lowerValueOfSwitchCase(const BodyNode* valueNode)
    {
        // A constant of an integer type has the type of the subject, which the
        // instruction compares it with.
        //
        const Value* constant = valueNode->value;
        if (isValueOfClass(constant, ValueClass::IntValue))
            return lowerConstant(constant);

        // The subject of an enum is lowered to the number of its case, which is an
        // integer of the type `Int`.
        //
        const DeclBinding* enumCase = getBindingOfPath(constant);
        SLANG_ASSERT(getLeafContent(enumCase)->contentClass == DeclContentClass::EnumCase);
        return m_builder.getIntValue(m_builder.getIntType(), getCountOfEnumCasesBefore(enumCase));
    }

    /// Is the block that the builder of `code` points at still open: does it lack the
    /// terminator that ends a block?
    ///
    bool isBlockOpen(CodeContext& code)
    {
        IRBlock* block = code.builder.getBlock();
        SLANG_ASSERT(block);
        return block->getTerminator() == nullptr;
    }

    /// End the current block of `code` with a jump to `target`, when the block is
    /// still open.
    ///
    void jumpIfBlockIsOpen(CodeContext& code, IRBlock* target)
    {
        if (isBlockOpen(code))
            code.builder.emitBranch(target);
    }

    /// Make `block` the block that the builder of `code` adds instructions to. The
    /// block that the builder points at must have its terminator.
    ///
    void startBlock(CodeContext& code, IRBlock* block)
    {
        SLANG_ASSERT(!isBlockOpen(code));
        code.owner->addBlock(block);
        code.builder.setInsertInto(block);
    }

    //
    // ## Expressions
    //

    /// Lower the expression `node`, which denotes a value, at the end of the code of
    /// `code`, and return the instruction of the value.
    ///
    IRInst* lowerExpr(CodeContext& code, const BodyNode* node)
    {
        IRBuilder& builder = code.builder;
        const IRBuilderSourceLocRAII sourceLocScope(&builder, getSourceLocOfNode(code, node));

        const ConstArrayView<const BodyNode*> children = node->children;
        switch (node->nodeClass)
        {
        // A `ValueExpr` that is no place and no callee is a constant, a reference to
        // a generic value parameter, or a reference to an enum case: the checker
        // does not let a function be used as a value.
        //
        case BodyNodeClass::ValueExpr:
            {
                const Value* value = node->value;
                if (!isValueOfClass(value, ValueClass::Path))
                    return lowerConstant(value);
                if (GenericValueParamDeclContent::contains(value))
                    return lowerCompileTimeValue(code.genericEnvironment, value);
                return lowerEnumCase(code, node);
            }

        case BodyNodeClass::Read:
            {
                const LoweredPlace place = lowerPlace(code, children[0]);
                if (!place.isAddress)
                    return place.inst;

                // The value of a constant stands where no code runs, so it can hold no
                // `load`.
                //
                if (!code.owner)
                {
                    reportNotSupported(
                        "a read of a variable in the value of a constant",
                        getRangeOfNode(*code.tree, node->syntaxNode));
                    return builder.getPoison(lowerType(code.genericEnvironment, node->classifier));
                }
                return builder.emitLoad(place.inst);
            }

        case BodyNodeClass::Call:
            return lowerCall(code, node);

        // A `Try` holds a call of a function that throws, and `lowerCall` lowers every
        // such call to a `tryCall` instruction with a block that sends the thrown
        // error on.
        //
        case BodyNodeClass::Try:
            return lowerCall(code, children[0]);

        case BodyNodeClass::Conditional:
            return lowerConditional(code, node);

        // A `Member` that is no place has a base that is none either. We state the type
        // of the field, which is the type of the node, because the builder can find it
        // only in a struct type, and the type of the base can be a `specialize`
        // instruction.
        //
        case BodyNodeClass::Member:
            {
                IRType* fieldType = lowerType(code.genericEnvironment, node->classifier);
                IRInst* base = lowerExpr(code, children[0]);
                IRInst* key = getKeyOfField(node);
                return builder.emitFieldExtract(fieldType, base, key);
            }

        // An `Element` that is no place has an array that is none either. The array
        // stands before the index in the source text, so we compute it first.
        //
        case BodyNodeClass::Element:
            {
                IRType* elementType = lowerType(code.genericEnvironment, node->classifier);
                IRInst* array = lowerExpr(code, children[0]);
                IRInst* index = lowerExpr(code, children[1]);
                return builder.emitElementExtract(elementType, array, index);
            }

        // A `BufferElement` that is no place is an element of a buffer that a program
        // only reads, which the IR loads from the buffer.
        //
        case BodyNodeClass::BufferElement:
            {
                IRType* elementType = lowerType(code.genericEnvironment, node->classifier);
                IRInst* operands[] = {lowerExpr(code, children[0]), lowerExpr(code, children[1])};
                return builder
                    .emitIntrinsicInst(elementType, Slang::kIROp_StructuredBufferLoad, 2, operands);
            }

        // The children of a `Swizzle` are its vector, and then a constant for the
        // position of each element that it names.
        //
        case BodyNodeClass::Swizzle:
            {
                IRInst* vector = lowerExpr(code, children[0]);
                List<uint32_t> positions;
                for (Index i = 1; i < children.getCount(); i++)
                    positions.add(uint32_t(getIntegerOfIntValue(children[i]->value)));
                return builder.emitSwizzle(
                    lowerType(code.genericEnvironment, node->classifier),
                    vector,
                    Slang::UInt(positions.getCount()),
                    positions.getBuffer());
            }

        case BodyNodeClass::MakeTuple:
            {
                // The tuple without elements is the value of the type `void`.
                //
                if (children.getCount() == 0)
                    return builder.getVoidValue();
                List<IRInst*> elements;
                for (const BodyNode* child : children)
                    elements.add(lowerExpr(code, child));
                return builder.emitMakeTuple(
                    lowerType(code.genericEnvironment, node->classifier),
                    elements);
            }

        case BodyNodeClass::MakeArray:
            {
                List<IRInst*> elements;
                for (const BodyNode* child : children)
                    elements.add(lowerExpr(code, child));
                return builder.emitMakeArray(
                    lowerType(code.genericEnvironment, node->classifier),
                    Slang::UInt(elements.getCount()),
                    elements.getBuffer());
            }

        // The `makeVector` instruction takes the parts of a `MakeVector` as they are: a
        // part that is a vector stands for its elements there as well.
        //
        case BodyNodeClass::MakeVector:
            {
                List<IRInst*> parts;
                for (const BodyNode* child : children)
                    parts.add(lowerExpr(code, child));
                return builder.emitMakeVector(
                    lowerType(code.genericEnvironment, node->classifier),
                    parts);
            }

        case BodyNodeClass::MakeVectorFromScalar:
            return builder.emitMakeVectorFromScalar(
                lowerType(code.genericEnvironment, node->classifier),
                lowerExpr(code, children[0]));

        default:
            break;
        }
        SLANG_UNREACHABLE("an expression that denotes no value in a module without errors");
    }

    /// Lower the expression `node`, which denotes a place, at the end of the code of
    /// `code`.
    ///
    LoweredPlace lowerPlace(CodeContext& code, const BodyNode* node)
    {
        IRBuilder& builder = code.builder;
        switch (node->nodeClass)
        {
        case BodyNodeClass::ValueExpr:
            return getPlaceOfValueExpr(code, node);

        case BodyNodeClass::ThisExpr:
            SLANG_ASSERT(code.instance.inst);
            return code.instance;

        // A `Member` that is a place has a base that is a place. The field has an
        // address of its own when the base has one, and is otherwise the part that
        // the field names of the value that the base is.
        //
        case BodyNodeClass::Member:
            {
                const BodyNode* base = node->children[0];
                SLANG_ASSERT(base->isPlace);
                const LoweredPlace basePlace = lowerPlace(code, base);

                // We state the type of the field, as `lowerExpr` does for a `Member`.
                //
                IRType* fieldType = lowerType(code.genericEnvironment, node->classifier);
                LoweredPlace place;
                place.isAddress = basePlace.isAddress;
                IRInst* key = getKeyOfField(node);
                if (basePlace.isAddress)
                {
                    IRType* typeOfAddress =
                        getTypeOfAddressOfPart(builder, basePlace.inst, fieldType);
                    place.inst = builder.emitFieldAddress(typeOfAddress, basePlace.inst, key);
                }
                else
                {
                    place.inst = builder.emitFieldExtract(fieldType, basePlace.inst, key);
                }
                return place;
            }

        // A `BufferElement` that is a place is an element of a buffer that a program
        // can write. The IR gives the address of the element in the memory of the
        // buffer.
        //
        case BodyNodeClass::BufferElement:
            {
                IRType* elementType = lowerType(code.genericEnvironment, node->classifier);
                IRInst* operands[] = {
                    lowerExpr(code, node->children[0]),
                    lowerExpr(code, node->children[1])};
                LoweredPlace place;
                place.isAddress = true;
                place.inst = builder.emitIntrinsicInst(
                    builder.getPtrType(elementType),
                    Slang::kIROp_RWStructuredBufferGetElementPtr,
                    2,
                    operands);
                return place;
            }

        // The IR uses the value of a parameter group as the address of its element: a
        // `load` of that value reads the element, and the address of a part of the
        // element is computed from it.
        //
        case BodyNodeClass::ParameterGroupElement:
            {
                LoweredPlace place;
                place.isAddress = true;
                place.inst = lowerExpr(code, node->children[0]);
                return place;
            }

        // An `Element` that is a place has an array that is a place. The element has
        // an address of its own when the array has one, and is otherwise the element
        // of the value that the array is. The array stands before the index in the
        // source text, so we lower its place before we compute the index.
        //
        case BodyNodeClass::Element:
            {
                const BodyNode* array = node->children[0];
                SLANG_ASSERT(array->isPlace);
                const LoweredPlace arrayPlace = lowerPlace(code, array);
                IRInst* index = lowerExpr(code, node->children[1]);

                IRType* elementType = lowerType(code.genericEnvironment, node->classifier);
                LoweredPlace place;
                place.isAddress = arrayPlace.isAddress;
                if (arrayPlace.isAddress)
                {
                    IRType* typeOfAddress =
                        getTypeOfAddressOfPart(builder, arrayPlace.inst, elementType);
                    place.inst = builder.emitElementAddress(typeOfAddress, arrayPlace.inst, index);
                }
                else
                {
                    place.inst = builder.emitElementExtract(elementType, arrayPlace.inst, index);
                }
                return place;
            }

        default:
            break;
        }
        SLANG_UNREACHABLE("an expression that denotes no place in a module without errors");
    }

    /// Get the place of the declaration that the `ValueExpr` `node` refers to: a
    /// parameter, a local variable, a variable with a storage rate, a program parameter
    /// or a compile-time constant.
    ///
    LoweredPlace getPlaceOfValueExpr(CodeContext& code, const BodyNode* node)
    {
        // A parameter or a local variable belongs to the code, which has recorded its
        // place. Every other declaration that such an expression refers to is a
        // declaration of a module.
        //
        const DeclBinding* binding = getBindingOfPath(node->value);
        if (const LoweredPlace* found = code.variables.tryGetValue(binding))
            return *found;

        LoweredPlace place;
        switch (getLeafContent(binding)->contentClass)
        {
        // `lowerDeclaration` lowers no variable with a storage rate that can name a
        // generic parameter, so such a variable has no instruction to use.
        //
        case DeclContentClass::StrandVar:
        case DeclContentClass::GroupSharedVar:
        case DeclContentClass::GlobalVar:
            if (canNameGenericParams(binding))
                break;
            place.inst = getVariableWithStorageRate(binding);
            place.isAddress = true;
            return place;

        // A program parameter is a value that the program is given, and no variable of
        // the module, so it has no address.
        //
        case DeclContentClass::ProgramParam:
            place.inst = getProgramParam(binding);
            return place;

        // A constant that lies in a generic declaration is the value of IR generics,
        // and a use names it at the generic arguments of its reference.
        //
        case DeclContentClass::CompileTimeConstant:
            place.inst = specializeForReference(
                code.genericEnvironment,
                node->value,
                getCompileTimeConstant(binding),
                lowerType(code.genericEnvironment, node->classifier));
            return place;

        default:
            break;
        }

        reportNotSupported(
            "the lowering of a use of this declaration to IR",
            getRangeOfNode(*code.tree, node->syntaxNode));
        return getPoisonPlace(code, node);
    }

    /// Get a stand-in for the place that the expression `node` denotes, when lowering
    /// cannot lower that expression.
    ///
    LoweredPlace getPoisonPlace(CodeContext& code, const BodyNode* node)
    {
        // A poison address stands for the place, so that the code that reads the place
        // and the code that writes to it both have an address to work on.
        //
        LoweredPlace place;
        place.inst = code.builder.getPoison(
            code.builder.getPtrType(lowerType(code.genericEnvironment, node->classifier)));
        place.isAddress = true;
        return place;
    }

    /// Get the key of the field that the `Member` `node` reaches.
    ///
    IRInst* getKeyOfField(const BodyNode* node)
    {
        // Lowering creates the key of a field when it creates the struct type that
        // declares the field, so we make sure that the struct type exists first.
        //
        const DeclBinding* field = getBindingOfPath(node->value);
        getInstOfTypeDeclaration(field->scope->owner->binding);
        return m_instsOfDeclarations.getValue(field);
    }

    /// Get the type of the address of a part of the type `partType`, in the value
    /// whose address is `baseAddress`: a field of a struct, or an element of an array.
    ///
    static IRType* getTypeOfAddressOfPart(IRBuilder& builder, IRInst* baseAddress, IRType* partType)
    {
        // The value of a parameter group stands for the address of its element, and the
        // type of such a value states no access and no address space. The address of a
        // part of the element is then a pointer with the default of each, as it is in
        // the IR that the legacy front end makes. The default access allows writing,
        // which the element does not, and the checker has reported each write to a part
        // of the element.
        //
        if (Slang::as<Slang::IRParameterGroupType>(baseAddress->getDataType()))
            return builder.getPtrType(partType);

        // The address of a part is a pointer that allows what the address of the
        // whole allows, and that points into the same address space.
        //
        auto typeOfBase = Slang::as<Slang::IRPtrTypeBase>(baseAddress->getDataType());
        SLANG_ASSERT(typeOfBase);
        return builder.getPtrType(
            partType,
            typeOfBase->getAccessQualifier(),
            typeOfBase->getAddressSpace(),
            typeOfBase->getDataLayout());
    }

    /// Lower the `Conditional` `node`.
    ///
    IRInst* lowerConditional(CodeContext& code, const BodyNode* node)
    {
        IRBuilder& builder = code.builder;
        IRType* type = lowerType(code.genericEnvironment, node->classifier);

        // The value of a constant stands where no code runs, so it cannot branch.
        //
        if (!code.owner)
        {
            reportNotSupported(
                "a conditional expression in the value of a constant",
                getRangeOfNode(*code.tree, node->syntaxNode));
            return builder.getPoison(type);
        }

        // The code computes only one of the two values, so each gets a block of its
        // own, as the statements of an `If` do. Each of the two blocks writes its value
        // to a variable, which the block after them reads. We use a variable, and not a
        // parameter of that block, because lowering keeps in a variable whatever code
        // can reach on more than one path, as it keeps a local `var`: a later pass of
        // the compiler turns such variables into values. A conditional of the type `()`
        // has no value to keep, so it gets no variable.
        //
        const ConstArrayView<const BodyNode*> children = node->children;
        IRInst* result = nullptr;
        if (type->getOp() != Slang::kIROp_VoidType)
            result = builder.emitVar(type);
        IRInst* condition = lowerExpr(code, children[0]);
        IRBlock* blockWhenTrue = builder.createBlock();
        IRBlock* blockWhenFalse = builder.createBlock();
        IRBlock* afterBlock = builder.createBlock();
        builder.emitIfElse(condition, blockWhenTrue, blockWhenFalse, afterBlock);

        startBlock(code, blockWhenTrue);
        lowerValueOfConditional(code, children[1], result);
        builder.emitBranch(afterBlock);

        startBlock(code, blockWhenFalse);
        lowerValueOfConditional(code, children[2], result);
        builder.emitBranch(afterBlock);

        startBlock(code, afterBlock);
        if (!result)
            return builder.getVoidValue();
        return builder.emitLoad(result);
    }

    /// Lower `node`, one of the two values of a conditional, and write its value to
    /// the variable `result` of the conditional. `result` is null for a conditional of
    /// the type `()`, which has no variable.
    ///
    void lowerValueOfConditional(CodeContext& code, const BodyNode* node, IRInst* result)
    {
        IRInst* value = lowerExpr(code, node);
        if (result)
            code.builder.emitStore(result, value);
    }

    /// Lower the `Call` `node`.
    ///
    IRInst* lowerCall(CodeContext& code, const BodyNode* node)
    {
        IRBuilder& builder = code.builder;
        const BodyNode* calleeNode = node->children[0];
        const Value* calleeReference = calleeNode->value;
        const DeclBinding* callee = getBindingOfPath(calleeReference);
        const ConstArrayView<const Value*> params = getParamsOfFuncType(calleeNode->classifier);
        SLANG_ASSERT(node->children.getCount() == params.getCount() + 1);

        List<IRInst*> arguments;
        for (Index i = 0; i < params.getCount(); i++)
        {
            arguments.add(lowerArgument(
                code,
                node->children[i + 1],
                getPassingModeOfFuncTypeParam(params[i]),
                calleeReference));
        }

        // A constructor of a scalar core type converts its one argument to that type,
        // which is a cast in the IR.
        //
        IRType* resultType = lowerType(code.genericEnvironment, node->classifier);
        if (isConstructorOfScalarCoreType(callee))
        {
            SLANG_ASSERT(arguments.getCount() == 1);
            return builder.emitCast(resultType, arguments[0]);
        }

        // A function of module scope of the core module stands for an operation of the
        // IR.
        //
        if (isMemberOfCoreModule(callee))
        {
            const CoreOperation& operation = getOperationOfCoreFunction(callee);
            if (operation.form == CoreOperationForm::Value)
                return emitCoreOperationOnValues(builder, operation, resultType, arguments);
            return emitCoreOperationOnPlace(code, node, operation, resultType, arguments);
        }

        // The value of a constant stands where no code runs, so it can hold no call.
        //
        if (!code.owner)
        {
            reportNotSupported(
                "a call of a function in the value of a constant",
                getRangeOfNode(*code.tree, node->syntaxNode));
            return builder.getPoison(resultType);
        }

        // A function of a byte address buffer type stands for an instruction of the IR
        // that loads from the buffer or stores to it.
        //
        if (isFunctionOfByteAddressBufferType(callee))
            return emitByteAddressBufferOperation(code, node, callee, resultType, arguments);

        IRInst* func = lowerCallee(code, calleeNode);
        const Value* errorType = getErrorTypeOfFuncType(calleeNode->classifier);
        if (!errorType)
            return builder.emitCallInst(resultType, func, arguments);

        // The IR calls a function that throws with a `tryCall` instruction, which ends
        // a block and names two blocks. When the call returns, control goes on in the
        // first block, which takes the result of the call as its parameter. When the
        // call throws, control goes on in the second block, which takes the thrown
        // error as its parameter. We send the thrown error on from that block, as we
        // do for a `Throw`.
        //
        IRBlock* successBlock = builder.createBlock();
        IRBlock* failureBlock = builder.createBlock();
        builder.emitTryCallInst(
            builder.getVoidType(),
            successBlock,
            failureBlock,
            func,
            Slang::UInt(arguments.getCount()),
            arguments.getBuffer());

        startBlock(code, failureBlock);
        IRInst* thrownError = builder.emitParam(lowerType(code.genericEnvironment, errorType));
        emitJumpToClauseOrThrow(code, errorType, thrownError);

        startBlock(code, successBlock);
        return builder.emitParam(resultType);
    }

    /// Get the instruction of the function that a call with the callee node
    /// `calleeNode` calls. The callee must be no function of the core module.
    ///
    IRInst* lowerCallee(CodeContext& code, const BodyNode* calleeNode)
    {
        // The type of the callee node is the function type of the callee at the
        // generic arguments of the reference to it.
        //
        const Value* calleeReference = calleeNode->value;
        const DeclBinding* callee = getBindingOfPath(calleeReference);
        IRType* funcType = lowerType(code.genericEnvironment, calleeNode->classifier);

        // A requirement of an interface that the call reaches through a witness is
        // what the witness table of that witness holds for the key of the
        // requirement.
        //
        if (calleeReference->valueClass == ValueClass::DynamicMemberRef)
        {
            return code.builder.emitLookupInterfaceMethodInst(
                funcType,
                lowerWitness(code.genericEnvironment, getBaseOfPath(calleeReference)),
                getKeyOfRequirement(callee));
        }

        // Any other callee is the IR function of a callable, at the generic arguments
        // of the reference. A requirement of an interface has no IR function, and the
        // checker reports each term that names one without a witness.
        //
        SLANG_ASSERT(!isRequirementOfInterface(callee));
        return specializeForReference(
            code.genericEnvironment,
            calleeReference,
            getInstOfCallable(callee),
            funcType);
    }

    /// Lower the argument `node` of a call of the callable that `calleeReference`
    /// refers to, for a parameter with the passing mode `passingMode`.
    ///
    IRInst* lowerArgument(
        CodeContext& code,
        const BodyNode* node,
        PassingMode passingMode,
        const Value* calleeReference)
    {
        IRBuilder& builder = code.builder;
        switch (passingMode)
        {
        case PassingMode::In:
            return lowerValueOfArgument(code, node, calleeReference);

        // The callee writes to the place of the argument, which the checker has shown
        // to allow writing, so the place has an address.
        //
        case PassingMode::Out:
        case PassingMode::InOut:
        case PassingMode::Ref:
            {
                const LoweredPlace place = lowerPlace(code, node);
                SLANG_ASSERT(place.isAddress);
                return place.inst;
            }

        // The callee reads the argument through a pointer, and the argument is a value,
        // so we give the value storage of its own for the call.
        //
        case PassingMode::Borrow:
            {
                IRInst* value = lowerValueOfArgument(code, node, calleeReference);
                IRInst* temporary = builder.emitVar(value->getDataType());
                builder.emitStore(temporary, value);
                return temporary;
            }
        }
        SLANG_UNREACHABLE("a parameter has no passing mode");
    }

    /// Lower the argument `node` of a call of the callable that `calleeReference`
    /// refers to, for a parameter that takes a value, and return the instruction of the
    /// value.
    ///
    IRInst* lowerValueOfArgument(
        CodeContext& code,
        const BodyNode* node,
        const Value* calleeReference)
    {
        // A `DefaultValue` stands nowhere but as such an argument, and it needs the
        // generic arguments of the callee, so `lowerExpr` does not handle it.
        //
        if (node->nodeClass == BodyNodeClass::DefaultValue)
            return lowerDefaultValue(code, node, calleeReference);
        return lowerExpr(code, node);
    }

    /// Emit the instruction of `operation`, an operation of the core module of the form
    /// `CoreOperationForm::Value`, on the values `arguments`, with the type
    /// `resultType`.
    ///
    IRInst* emitCoreOperationOnValues(
        IRBuilder& builder,
        const CoreOperation& operation,
        IRType* resultType,
        List<IRInst*>& arguments)
    {
        if (arguments.getCount() == 2)
            makeVectorFromScalarOperandIfOtherIsVector(builder, arguments[0], arguments[1]);
        return builder.emitIntrinsicInst(
            resultType,
            operation.op,
            Slang::UInt(arguments.getCount()),
            arguments.getBuffer());
    }

    /// Emit the instructions of `operation`, an operation of the core module that
    /// changes a place, for the `Call` `node`: a compound assignment, an increment or a
    /// decrement.
    ///
    /// `arguments` must hold the lowered arguments of the call, the first of which is
    /// the address of the place, and `resultType` must be the IR type of the call.
    /// Returns the value of the call.
    ///
    IRInst* emitCoreOperationOnPlace(
        CodeContext& code,
        const BodyNode* node,
        const CoreOperation& operation,
        IRType* resultType,
        const List<IRInst*>& arguments)
    {
        IRBuilder& builder = code.builder;

        // The value of a constant stands where no code runs, so it cannot read a place
        // and write to it. After the report, a compound assignment needs no value, and
        // an increment or a decrement gets a placeholder for its value.
        //
        if (!code.owner)
        {
            reportNotSupported(
                "an operator that changes its operand in the value of a constant",
                getRangeOfNode(*code.tree, node->syntaxNode));
            if (operation.form == CoreOperationForm::CompoundAssignment)
                return builder.getVoidValue();
            return builder.getPoison(resultType);
        }

        // The first argument is the address of the place that the call changes: we read
        // the value that the place holds, apply the operation to that value and to a
        // second operand, and write the result back. Every argument is computed by now,
        // so the read sees what the computation of a second argument did to the place.
        //
        IRInst* address = arguments[0];
        IRInst* valueBefore = builder.emitLoad(address);
        IRType* type = valueBefore->getDataType();

        // The second operand of a compound assignment is its second argument. An
        // increment or a decrement has the number one of the type of the place in its
        // stead.
        //
        IRInst* secondOperand = nullptr;
        if (operation.form == CoreOperationForm::CompoundAssignment)
            secondOperand = arguments[1];
        else if (Slang::isFloatingType(type))
            secondOperand = builder.getFloatValue(type, 1.0);
        else
            secondOperand = builder.getIntValue(type, 1);

        IRInst* operands[] = {valueBefore, secondOperand};
        makeVectorFromScalarOperandIfOtherIsVector(builder, operands[0], operands[1]);
        IRInst* valueAfter = builder.emitIntrinsicInst(type, operation.op, 2, operands);
        builder.emitStore(address, valueAfter);

        switch (operation.form)
        {
        case CoreOperationForm::CompoundAssignment:
            return builder.getVoidValue();
        case CoreOperationForm::IncrementOrDecrementGivingNewValue:
            return valueAfter;
        case CoreOperationForm::IncrementOrDecrementGivingOldValue:
            return valueBefore;
        case CoreOperationForm::Value:
            break;
        }
        SLANG_UNREACHABLE("a form of core operation that changes no place");
    }

    /// Where one of the two operands of an operation of the core module is a vector and
    /// the other has the type of its elements, replace the other with the vector of the
    /// same type whose elements all have its value. The function changes nothing for
    /// two vectors, and for two operands that are no vectors.
    ///
    /// An instruction of the IR that works on the elements of a vector takes two
    /// vectors, where a function of the core module can take a vector and a value for
    /// each of its elements to work with.
    ///
    void makeVectorFromScalarOperandIfOtherIsVector(
        IRBuilder& builder,
        IRInst*& ioLeft,
        IRInst*& ioRight)
    {
        IRType* leftType = ioLeft->getDataType();
        IRType* rightType = ioRight->getDataType();
        const bool isLeftVector = Slang::as<Slang::IRVectorType>(leftType) != nullptr;
        const bool isRightVector = Slang::as<Slang::IRVectorType>(rightType) != nullptr;
        if (isLeftVector == isRightVector)
            return;
        if (isLeftVector)
            ioRight = builder.emitMakeVectorFromScalar(leftType, ioRight);
        else
            ioLeft = builder.emitMakeVectorFromScalar(rightType, ioLeft);
    }

    /// Check what lowering requires of the core module:
    ///
    /// - Each of its structs is a core type, and a scalar core type has a basic type of
    ///   the IR.
    /// - Only a scalar core type declares a constructor, and each constructor has one
    ///   parameter, so that a call of it is a cast.
    /// - Only a byte address buffer type declares a function, and lowering has an
    ///   operation for each such function.
    /// - Lowering has an operation for each function of module scope of the core
    ///   module.
    ///
    /// The function does not check what lowering requires of the parameters of a
    /// function that has an operation, which the documentation of `kCoreOperations` and
    /// of `kByteAddressBufferOperations` states.
    ///
    /// A declaration that does not meet a requirement fails an assertion here, whether
    /// or not the module that is lowered uses the declaration. A generic core type is a
    /// type only at generic arguments, so a generic core type that
    /// `lowerTypeOfGenericCoreType` has no case for fails there, when a module uses it.
    ///
    void checkCoreModule()
    {
        const DeclBinding* coreModule = m_compileScope.coreModule;
        SLANG_ASSERT(coreModule);
        for (const DeclBinding* binding : coreModule->content->memberScope->bindings)
        {
            const DeclContent* content = getLeafContent(binding);
            if (content->contentClass == DeclContentClass::Func)
            {
                getOperationOfCoreFunction(binding);
                continue;
            }
            if (content->contentClass != DeclContentClass::Struct)
                continue;

            // The two calls fail for a struct that is no core type, and for a scalar
            // core type without a basic type of the IR.
            //
            const CoreType coreType = getCoreTypeOfDeclaration(binding);
            if (isScalarCoreType(coreType))
                getTypeOfScalarCoreType(coreType);

            for (const DeclBinding* member : content->memberScope->bindings)
            {
                const DeclContent* contentOfMember = getLeafContent(member);
                switch (contentOfMember->contentClass)
                {
                case DeclContentClass::Constructor:
                    SLANG_RELEASE_ASSERT(isScalarCoreType(coreType));
                    SLANG_RELEASE_ASSERT(contentOfMember->parameterScope->bindings.getCount() == 1);
                    break;

                // The call fails for a function without an operation.
                //
                case DeclContentClass::Func:
                    SLANG_RELEASE_ASSERT(isByteAddressBufferCoreType(coreType));
                    getOperationOfByteAddressBufferFunction(member);
                    break;

                default:
                    break;
                }
            }
        }
    }

    /// Get the operation that the function of `binding`, a function of module scope of
    /// the core module, stands for.
    ///
    const CoreOperation& getOperationOfCoreFunction(const DeclBinding* binding)
    {
        const OperatorFixity fixity = getFixityOfFunction(binding);
        for (const CoreOperation& operation : kCoreOperations)
        {
            if (operation.fixity != fixity)
                continue;
            if (binding->name == UnownedStringSlice(operation.name))
                return operation;
        }
        SLANG_UNREACHABLE("the core module declares a function that lowering has no operation for");
    }

    /// Get the IR constant of the constant `value`.
    ///
    IRInst* lowerConstant(const Value* value)
    {
        switch (value->valueClass)
        {
        case ValueClass::IntValue:
            return m_builder.getIntValue(
                lowerType(m_emptyGenericEnvironment, getStoredClassifier(value)),
                getIntegerOfIntValue(value));

        case ValueClass::FloatValue:
            return m_builder.getFloatValue(
                lowerType(m_emptyGenericEnvironment, getStoredClassifier(value)),
                getNumberOfFloatValue(value));

        case ValueClass::BoolValue:
            return m_builder.getBoolValue(getTruthValueOfBoolValue(value));

        default:
            break;
        }
        SLANG_UNREACHABLE("a value that is no constant of a module without errors");
    }

    //
    // ## Helpers
    //

    /// Get the fact of the analysis `analysis` about the declaration of `binding`,
    /// which the check of the module has left in the analysis tables.
    ///
    const AnalysisResult& getFact(Analysis analysis, const DeclBinding* binding) const
    {
        AnalysisKey key;
        key.analysis = analysis;
        key.binding = binding;
        return getFact(key);
    }

    /// Get the fact with the key `key`, which the check of the module has left in the
    /// analysis tables.
    ///
    const AnalysisResult& getFact(const AnalysisKey& key) const
    {
        const AnalysisResult* result = m_compileScope.analyses.findResult(key);
        SLANG_ASSERT(result);
        return *result;
    }

    /// Give `inst` the name of the declaration of `binding` as a hint for a reader of
    /// the IR, when the declaration has a name. The name of a member of a type follows
    /// the names of the types around it, as in `Outer.Inner.member`, and a constructor
    /// has the name `init`.
    ///
    void addNameHint(IRInst* inst, const DeclBinding* binding)
    {
        const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
        UnownedStringSlice name = binding->name;
        if (contentClass == DeclContentClass::Constructor)
            name = UnownedStringSlice("init");
        if (name.getLength() == 0)
            return;

        // The owner of the scope that holds a binding is the declaration around it. A
        // parameter, generic or not, and a local variable keep their own name alone.
        //
        StringBuilder qualifiedName;
        if (!isNameHintUnqualified(contentClass))
            appendNamesOfTypesAround(qualifiedName, binding);
        qualifiedName << name;
        m_builder.addNameHintDecoration(inst, qualifiedName.getUnownedSlice());
    }

    /// Append to `builder` the link name of the declaration of `binding`.
    ///
    /// A *link name* is a name that lowering makes for a declaration, and that tells
    /// the declaration from every other declaration of its module, and from the
    /// declarations of an IR module with another name. After the prefix `_SR`, which
    /// marks a name that this lowering made, it has one part for each declaration from
    /// the module down to the declaration itself. A part is the length of a name and
    /// then the name: for the module, the name of the IR module that `lowerModule`
    /// fills, and for any other declaration, its own name. Where the scope of the
    /// declaration holds earlier declarations of the same name, which is so for
    /// overloaded functions and for declarations without a name, the number of those
    /// declarations follows between two `_`.
    ///
    void appendLinkNameOfDeclaration(StringBuilder& builder, const DeclBinding* binding)
    {
        const DeclBinding* container = getBindingOfContainer(binding);
        if (!container)
        {
            // The source code of a module need not state a name for it, and two modules
            // of a program can state one name. The caller of `lowerModule` names the IR
            // module, and is the one to know which IR modules a program links together.
            //
            const Slang::Name* nameOfIRModule = m_irModule->getName();
            const UnownedStringSlice nameOfModule =
                nameOfIRModule ? nameOfIRModule->text.getUnownedSlice() : UnownedStringSlice();
            builder << "_SR" << nameOfModule.getLength() << nameOfModule;
            return;
        }
        appendLinkNameOfDeclaration(builder, container);
        builder << binding->name.getLength() << binding->name;

        Index earlierDeclarationsOfName = 0;
        for (const DeclBinding* sibling : binding->scope->bindings)
        {
            if (sibling == binding)
                break;
            if (sibling->name == binding->name)
                earlierDeclarationsOfName++;
        }
        if (earlierDeclarationsOfName != 0)
            builder << "_" << earlierDeclarationsOfName << "_";
    }

    /// Is the name hint of a declaration with the leaf content class `contentClass` its
    /// name alone, without the names of the types around it?
    ///
    static bool isNameHintUnqualified(DeclContentClass contentClass)
    {
        switch (contentClass)
        {
        case DeclContentClass::Param:
        case DeclContentClass::GenericTypeParam:
        case DeclContentClass::GenericValueParam:
        case DeclContentClass::LocalBinding:
            return true;
        default:
            return false;
        }
    }

    /// Append to `builder` the name of each type that the declaration of `binding` is
    /// nested in, from the outermost inward, each followed by a `.`. A member of an
    /// extension counts as nested in the extended type of the extension.
    ///
    void appendNamesOfTypesAround(StringBuilder& builder, const DeclBinding* binding)
    {
        const DeclBinding* container = binding->scope->owner->binding;
        if (container->content->contentClass == DeclContentClass::Module)
            return;

        // An extension has no name, and its members are there for its extended type, so
        // that type is what names them.
        //
        if (getLeafContent(container)->contentClass == DeclContentClass::Extension)
        {
            const Value* extendedType = getFact(Analysis::ExtendedType, container).value;
            SLANG_ASSERT(isNominalType(extendedType));
            const DeclBinding* declarationOfExtendedType = getBindingOfPath(extendedType);
            appendNamesOfTypesAround(builder, declarationOfExtendedType);
            builder << declarationOfExtendedType->name << ".";
            return;
        }
        appendNamesOfTypesAround(builder, container);
        builder << container->name << ".";
    }

    /// Get the source location that the instructions of `node` carry.
    ///
    SourceLoc getSourceLocOfNode(const CodeContext& code, const BodyNode* node) const
    {
        return getRangeOfNode(*code.tree, node->syntaxNode).begin;
    }

    /// Get the source location that the instruction of the declaration of `binding`
    /// carries.
    ///
    SourceLoc getSourceLocOfDeclaration(const DeclBinding* binding) const
    {
        return getRangeToReport(binding).begin;
    }

    /// Report that lowering does not support `construct` yet, at `range`. `construct`
    /// is a noun phrase with an article.
    ///
    void reportNotSupported(const char* construct, SourceRange range)
    {
        m_sink->diagnose(Diagnostics::NotSupportedYet{.construct = construct, .location = range});
    }

    /// Report that lowering does not support the declaration of `binding` yet, unless
    /// it has already reported that declaration.
    ///
    /// The walk over the declarations of a module and each use of a type that a
    /// declaration declares both arrive here, and one report says all that there is to
    /// say about the declaration.
    ///
    void reportUnsupportedDeclaration(const DeclBinding* binding)
    {
        if (!m_reportedDeclarations.add(binding))
            return;
        reportNotSupported("the lowering of this declaration to IR", getRangeToReport(binding));
    }

    const CompileScope& m_compileScope;

    /// The records that the caller of `lowerModule` passed: one for each entry point
    /// whose IR function gets the decorations of an entry point.
    ///
    ConstArrayView<EntryPointDecorations> m_decorationsOfEntryPoints;

    /// The records that the caller of `lowerModule` passed: one for each program
    /// parameter and for each field whose IR instruction the module exports.
    ///
    ConstArrayView<ExportOfDeclaration> m_exportsOfDeclarations;

    IRModule* m_irModule;
    DiagnosticSink* m_sink;

    /// The builder that adds what belongs to the module, and not to the generics of one
    /// declaration: the key and the entry of a field, the key of a requirement of an
    /// interface, an IR global variable, a global parameter, a constant that lies in no
    /// generic declaration, and each type, each `specialize` instruction and each
    /// `lookupWitness` instruction. A `lookupWitness` instruction stands for an
    /// associated type through a witness, or for the witness of a conformance
    /// requirement through a witness.
    ///
    /// A type, a `specialize` instruction or a `lookupWitness` instruction can have an
    /// IR parameter of a generic among its operands, and then has to stand in the
    /// block of that generic. It does, because the IR marks those instructions as
    /// hoistable: the IR builder chooses the place of a hoistable instruction from the
    /// operands of the instruction, whatever the insertion point of the builder is. An
    /// instruction that is not hoistable and that can use an IR parameter of a generic
    /// needs the builder of its declaration (`GenericsOfDeclaration::builder`) or of
    /// its code instead.
    ///
    IRBuilder m_builder;

    /// The generic environment of code that can name no generic parameter.
    ///
    const GenericEnvironment m_emptyGenericEnvironment;

    /// The instruction that a use of a declaration refers to, for each declaration that
    /// has one so far:
    ///
    /// - The type of a struct, of an enum or of an interface
    /// - The key of a field, or of a requirement of an interface
    /// - The function of a callable that is no requirement of an interface
    /// - The witness table of a conformance
    /// - The IR global variable of a variable with a storage rate, the global parameter
    ///   of a program parameter, or the constant of a compile-time constant
    ///
    /// For a struct, an enum, an interface, a callable, a conformance or a compile-time
    /// constant that is generic, or that lies in a generic declaration, the instruction
    /// is the outermost of the IR generics that hold the type, the function, the
    /// witness table or the constant.
    ///
    /// For a declaration of `m_reportedDeclarations` that something uses as a type,
    /// the instruction is `void`, a stand-in that is no generic.
    ///
    Dictionary<const DeclBinding*, IRInst*> m_instsOfDeclarations;

    /// The witness tables that a conformance has given their entries.
    ///
    Slang::HashSet<IRInst*> m_witnessTablesWithEntries;

    /// The callables that have a body, in the order in which they got their IR
    /// function. `lowerQueuedBodies` lowers the body of each in that order.
    ///
    List<QueuedCallable> m_queuedCallables;

    /// The declarations that `reportUnsupportedDeclaration` has reported. The
    /// instruction of such a declaration, where it has one, is a stand-in.
    ///
    Slang::HashSet<const DeclBinding*> m_reportedDeclarations;
};

/// Is `binding` the binding of an entry point of module scope of `module` that has no
/// generic parameter?
///
bool isNonGenericEntryPointOfModule(const CheckedModule& module, const DeclBinding* binding)
{
    // The content of a declaration without generic parameters is its own leaf content,
    // so the class of the content says that the declaration is an entry point and that
    // it is not generic.
    //
    if (!binding || binding->content->contentClass != DeclContentClass::EntryPoint)
        return false;
    for (const DeclBinding* member : module.binding->content->memberScope->bindings)
    {
        if (member == binding)
            return true;
    }
    return false;
}

/// Assert what `lowerModule` requires of `decorationsOfEntryPoints`, the records that
/// its caller passes for the entry points of `module`.
///
void assertDecorationsOfEntryPointsAreValid(
    const CheckedModule& module,
    ConstArrayView<EntryPointDecorations> decorationsOfEntryPoints)
{
    for (Index i = 0; i < decorationsOfEntryPoints.getCount(); i++)
    {
        const DeclBinding* binding = decorationsOfEntryPoints[i].binding;
        SLANG_ASSERT(isNonGenericEntryPointOfModule(module, binding));
        for (Index j = 0; j < i; j++)
            SLANG_ASSERT(decorationsOfEntryPoints[j].binding != binding);
    }
    SLANG_UNUSED(module);
}

/// Is `binding` the binding of a program parameter of module scope of `module`, or of a
/// field of a struct of `module`?
///
bool isProgramParamOrFieldOfModule(const CheckedModule& module, const DeclBinding* binding)
{
    if (!binding)
        return false;
    switch (getLeafContent(binding)->contentClass)
    {
    case DeclContentClass::ProgramParam:
        return binding->scope == module.binding->content->memberScope;

    // A struct of the module can lie in another declaration of the module, so we look
    // for the module among the declarations that hold the field, at any depth.
    //
    case DeclContentClass::Field:
        for (const Scope* scope = binding->scope; scope; scope = scope->owner->binding->scope)
        {
            if (scope->owner->binding == module.binding)
                return true;
        }
        return false;

    default:
        return false;
    }
}

/// Assert what `lowerModule` requires of `exportsOfDeclarations`, the records that its
/// caller passes for the program parameters and the fields of `module`.
///
void assertExportsOfDeclarationsAreValid(
    const CheckedModule& module,
    ConstArrayView<ExportOfDeclaration> exportsOfDeclarations)
{
    for (Index i = 0; i < exportsOfDeclarations.getCount(); i++)
    {
        const DeclBinding* binding = exportsOfDeclarations[i].binding;
        SLANG_ASSERT(isProgramParamOrFieldOfModule(module, binding));
        SLANG_ASSERT(exportsOfDeclarations[i].exportedName.getLength() != 0);
        for (Index j = 0; j < i; j++)
            SLANG_ASSERT(exportsOfDeclarations[j].binding != binding);
    }
    SLANG_UNUSED(module);
}

} // namespace

Slang::BaseType getBaseTypeOfScalarCoreType(CoreType coreType)
{
    switch (coreType)
    {
    case CoreType::Bool:
        return Slang::BaseType::Bool;

    case CoreType::Int8:
        return Slang::BaseType::Int8;
    case CoreType::Int16:
        return Slang::BaseType::Int16;
    case CoreType::Int32:
    case CoreType::Int:
        return Slang::BaseType::Int;
    case CoreType::IntPtr:
        return Slang::BaseType::IntPtr;
    case CoreType::Int64:
        return Slang::BaseType::Int64;

    case CoreType::UInt8:
        return Slang::BaseType::UInt8;
    case CoreType::UInt16:
        return Slang::BaseType::UInt16;
    case CoreType::UInt32:
    case CoreType::UInt:
        return Slang::BaseType::UInt;
    case CoreType::UIntPtr:
        return Slang::BaseType::UIntPtr;
    case CoreType::UInt64:
        return Slang::BaseType::UInt64;

    case CoreType::Float16:
        return Slang::BaseType::Half;
    case CoreType::Float32:
        return Slang::BaseType::Float;
    case CoreType::Float64:
        return Slang::BaseType::Double;

    default:
        break;
    }
    SLANG_UNREACHABLE("a core type that is no scalar core type");
}

void lowerModule(
    const CompileScope& compileScope,
    const CheckedModule& module,
    ConstArrayView<EntryPointDecorations> decorationsOfEntryPoints,
    ConstArrayView<ExportOfDeclaration> exportsOfDeclarations,
    Slang::IRModule* irModule,
    DiagnosticSink* sink)
{
    SLANG_ASSERT(irModule);
    assertDecorationsOfEntryPointsAreValid(module, decorationsOfEntryPoints);
    assertExportsOfDeclarationsAreValid(module, exportsOfDeclarations);
    Lowerer lowerer(compileScope, decorationsOfEntryPoints, exportsOfDeclarations, irModule, sink);
    lowerer.lowerDeclarationsOfScope(module.binding->content->memberScope);
    lowerer.lowerQueuedBodies();
}

} // namespace SlangRemastered
