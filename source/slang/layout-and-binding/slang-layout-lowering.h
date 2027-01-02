// slang-layout-lowering.h
#pragma once

/// This file declares the lowering of the layout of a program to IR.
///
/// The back end reads the layout of a program from IR. `lowerProgramLayoutToIR()`
/// builds that IR from a `ProgramLayout`: the layout of the global scope becomes a
/// decoration of the module instruction, and the layouts of a global shader parameter
/// and of an entry point become decorations of an instruction that stands for the
/// parameter, or for the function of the entry point.
///
/// A layout names declarations of the AST, and the IR of the layout has to name the IR
/// instructions that the front end lowered those declarations to. Only the front end
/// that compiled the program knows those instructions, so the lowering asks a
/// `LayoutLoweringFrontEnd` for them.
///

#include "slang/ast/slang-ast-all.h"
#include "slang/ir/slang-ir.h"
#include "slang/slang-capability.h"

namespace Slang
{

class DiagnosticSink;
class ProgramLayout;

/// What the lowering of the layout of a program to IR asks of the front end that
/// compiled the program.
///
/// Each function gives an instruction of the IR module of the layout. For a declaration
/// that the layout names, the instruction stands for the declaration: IR linking joins
/// it with the instruction that the front end lowered the declaration to, so it has to
/// import the name under which the front end exported that other instruction. The
/// lowering decorates the instruction with a layout, and IR linking gives the
/// decoration to the other instruction.
///
/// An implementation must give the same instruction each time that the lowering asks
/// for one declaration, because the lowering can meet a declaration more than once, as
/// it meets a field of a type that two parameters have. Only `getFuncOfEntryPoint()`
/// may return null.
///
class LayoutLoweringFrontEnd
{
public:
    /// Get the instruction that stands for the global shader parameter that `varDecl`
    /// declares.
    ///
    /// The lowering also uses the instruction as the key of the parameter in the layout
    /// of the global scope, which is the layout of a structure whose fields are the
    /// global shader parameters.
    ///
    virtual IRInst* getInstOfGlobalShaderParam(Decl* varDecl) = 0;

    /// Get the key that stands for the field of a structure type that `fieldDecl`
    /// declares.
    ///
    virtual IRInst* getKeyOfField(Decl* fieldDecl) = 0;

    /// Get a key for the field at `fieldIndex` of `type`, a type whose layout is that
    /// of a structure and whose fields have no declarations, as the elements of a tuple
    /// type have none.
    ///
    /// No declaration stands behind such a field, so the key imports no name. A front
    /// end whose programs have no such type can fail for this call.
    ///
    virtual IRInst* getKeyOfFieldWithoutDecl(Type* type, Index fieldIndex) = 0;

    /// Get the instruction that stands for the function of the entry point
    /// `funcDeclRef`, or null when the front end has no such instruction, in which
    /// case the IR gets no layout for the entry point.
    ///
    virtual IRInst* getFuncOfEntryPoint(DeclRef<FuncDecl> funcDeclRef) = 0;

protected:
    /// The lowering does not own the front end that it is given, so nothing deletes an
    /// object through this interface.
    ///
    ~LayoutLoweringFrontEnd() = default;
};

/// Lower `programLayout` to IR, with `builder`, which must insert into the module
/// instruction of an IR module.
///
/// The function adds these decorations:
///
/// - The layout of the global scope, on the module instruction
/// - The layout of each global shader parameter, on the instruction that `frontEnd`
///   gives for the parameter
/// - The layout of each entry point, on the instruction that `frontEnd` gives for the
///   function of the entry point
/// - On that same instruction, a decoration for each version of SPIR-V or of Metal
///   among the capabilities that the entry point requires, and the decoration that
///   `lowerEntryPointShader64BitIndexingRequirement()` adds
///
/// An entry point gets no decoration when it has no declaration in the AST, as an entry
/// point of a module that was loaded from its serialized form has none, or when
/// `frontEnd` gives no instruction for its function. The layout of every other entry
/// point must hold the capabilities that the entry point requires.
///
/// The function reports to `sink` a type that is nested too deeply to lay out. `sink`
/// can be null, and the function then reports nothing.
///
void lowerProgramLayoutToIR(
    ProgramLayout* programLayout,
    IRBuilder* builder,
    LayoutLoweringFrontEnd& frontEnd,
    DiagnosticSink* sink);

/// Decorate `entryPointInst`, the IR function of an entry point, when `caps`, the
/// capabilities that the entry point requires, hold the capability of 64-bit indexing
/// in shaders.
///
void lowerEntryPointShader64BitIndexingRequirement(
    IRBuilder* builder,
    IRInst* entryPointInst,
    CapabilitySet const& caps);

} // namespace Slang
