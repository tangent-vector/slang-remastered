// slang-layout-lowering.h
#pragma once

//
// This file declares the lowering of the layout of a program to IR.
//
// The back end reads the layout of a program from IR. `lowerProgramLayoutToIR()` builds
// that IR from a `ProgramLayout`: the layout of the global scope becomes a decoration
// of the module instruction, and the layout of each entry point becomes a decoration of
// an instruction that stands for the function of the entry point.
//
// A layout names declarations of the AST, and the IR of the layout has to name the IR
// instructions that the front end lowered those declarations to. Only the front end
// that compiled the program knows those instructions, so the lowering asks a
// `LayoutLoweringFrontEnd` for them.
//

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
/// Each function gives the instruction that stands, in the IR module of the layout, for
/// a declaration that the layout names. IR linking joins that instruction with the
/// instruction that the front end lowered the declaration to, so the instruction is
/// usually a declaration that imports the mangled name of the other one.
///
class LayoutLoweringFrontEnd
{
public:
    /// Get the instruction that stands for the global shader parameter that `varDecl`
    /// declares.
    ///
    virtual IRInst* getInstOfGlobalShaderParam(Decl* varDecl) = 0;

    /// Get the key that stands for the field of a structure type that `fieldDecl`
    /// declares.
    ///
    virtual IRInst* getKeyOfField(Decl* fieldDecl) = 0;

    /// Get the key that stands for the field at `fieldIndex` of `type`, a type whose
    /// layout is that of a structure and whose fields have no declarations, as the
    /// elements of a tuple type have none.
    ///
    virtual IRInst* getKeyOfFieldWithoutDecl(Type* type, Index fieldIndex) = 0;

    /// Get the instruction that stands for the function of the entry point
    /// `funcDeclRef`, or null when the front end has no such instruction, in which
    /// case the IR gets no layout for the entry point.
    ///
    virtual IRInst* getFuncOfEntryPoint(DeclRef<FuncDecl> funcDeclRef) = 0;

protected:
    ~LayoutLoweringFrontEnd() = default;
};

/// Lower `programLayout` to IR, with `builder`, which must insert into the module
/// instruction of an IR module.
///
/// The function decorates the module instruction with the layout of the global scope,
/// and the instruction that `frontEnd` gives for each entry point with the layout of
/// that entry point. It reports to `sink` a type that is nested too deeply to lay out.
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
