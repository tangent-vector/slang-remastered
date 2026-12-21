// slang-remastered-shim-stubs.cpp

//
// # Stubs for the Legacy Front-End Objects
//
// The compiler's common objects use functions that only the legacy front-end objects
// define; `source/slang/compiler.md` defines the two sets of object files, and `shim.md`
// says what counts as a use. The remastered library links the common objects without the
// legacy front-end objects, so the linker needs another definition of each of those
// functions.
//
// A *stub* is such a definition that does not provide the service of the function that it
// defines: when it is called, it raises an internal error whose message names the function.
// This file contains every stub of the remastered library.
//
// The stubs are in groups. Each group contains the stubs that one change to the compiler
// would make unnecessary, and `shim.md` describes that change under the heading that the
// group has in this file. None of those changes has been made.
//
// The build guarantees that no stub is missing, because the linker cannot link the
// remastered library and its `slangc` when the common objects use a function that has no
// definition. The guarantee needs the link of `slangc`, because the library can be built as
// a static library, which nothing links until a program does. Nothing reports a stub whose
// last use has gone, so the two rules below are what keeps such stubs out of this file.
//
// Attention: a change to this file must follow two rules:
//
// - Add a stub only when a build of the remastered library and its `slangc` fails to link
//   without it. A stub that no build needs records a dependency that does not exist.
//
// - Remove a stub in the change that makes its function available to the remastered
//   library, or that removes the last use of the function from the common objects.
//

#include "slang/lower-to-ir/slang-lower-to-ir.h"
#include "slang/parser/slang-parser.h"
#include "slang/preprocessor/slang-preprocessor.h"
#include "slang/semantic-checking/slang-check-impl.h"
#include "slang/semantic-checking/slang-lookup.h"
#include "slang/slang-compiler.h"

namespace Slang
{

/// Signal that code in this library called a stub.
///
/// `functionName` is the name of the function that the stub defines, qualified by its class
/// when the function is a member.
///
/// Raises the `Unimplemented` signal with a message that names `functionName`, and does
/// not return.
///
[[noreturn]] static void signalCallToStub(const char* functionName)
{
    StringBuilder message;
    message << "this library does not link the legacy front-end objects, which define `"
            << functionName << "`";
    SLANG_UNIMPLEMENTED_X(message.getBuffer());
}

/// Define a stub for the function `NAME`.
///
/// `PARAMS` is the parenthesized list of the types of the function's parameters. The
/// arguments after it spell the type of the function's result, which can contain commas.
///
/// The macro expands to a function definition with a trailing result type, of the form
/// `auto NAME PARAMS -> RESULT { ... }`, which is what lets the type of the result come last.
///
/// The stub passes `NAME` to `signalCallToStub()`, so the name in the message cannot differ
/// from the name of the function.
///
#define SLANG_DEFINE_STUB(NAME, PARAMS, ...) \
    auto NAME PARAMS->__VA_ARGS__            \
    {                                        \
        signalCallToStub(#NAME);             \
    }

//
// ## Functions to Move into the Common Objects
//

SLANG_DEFINE_STUB(unwrapModifiedType, (Type*), Type*)
SLANG_DEFINE_STUB(isInterfaceType, (Type*), bool)
SLANG_DEFINE_STUB(isEnumType, (Type*), EnumDecl*)
SLANG_DEFINE_STUB(
    doesTypeHaveAnUnusedBitPatternThatCanBeUsedForOptionalRepresentation,
    (Type*),
    bool)
SLANG_DEFINE_STUB(findBaseStructType, (ASTBuilder*, DeclRef<StructDecl>), DeclRefType*)
SLANG_DEFINE_STUB(isStaticScopeDecl, (Decl*), ContainerDecl*)
SLANG_DEFINE_STUB(addSiblingScopeForContainerDecl, (ASTBuilder*, Scope*, ContainerDecl*), void)
SLANG_DEFINE_STUB(
    getCanonicalGenericConstraints,
    (ASTBuilder*, DeclRef<ContainerDecl>),
    OrderedDictionary<GenericTypeParamDeclBase*, List<Type*>>)
SLANG_DEFINE_STUB(
    getCanonicalGenericConstraints2,
    (ASTBuilder*, DeclRef<ContainerDecl>),
    OrderedDictionary<Type*, List<Type*>>)
SLANG_DEFINE_STUB(registerBuiltinDecl, (ASTBuilder*, Decl*), void)
SLANG_DEFINE_STUB(collectBuiltinDeclsThatNeedRegistration, (ModuleDecl*, List<Decl*>&), void)
SLANG_DEFINE_STUB(getParamPassingMode, (ParamDecl*), ParamPassingMode)
SLANG_DEFINE_STUB(addModifier, (ModifiableSyntaxNode*, Modifier*), void)
SLANG_DEFINE_STUB(refineLookup, (LookupResult const&, LookupMask), LookupResult)
SLANG_DEFINE_STUB(AddToLookupResult, (LookupResult&, LookupResultItem), void)
SLANG_DEFINE_STUB(Type::_resolveImplOverride, (), Val*)
SLANG_DEFINE_STUB(SubtypeWitness::_resolveImplOverride, (), Val*)
SLANG_DEFINE_STUB(SubtypeWitness::getOverloadResolutionCost, (), ConversionCost)
SLANG_DEFINE_STUB(getReflectionName, (VarDeclBase*), Name*)
SLANG_DEFINE_STUB(getParamInfo, (ASTBuilder*, DeclRef<ParamDecl>), ParamInfo)
SLANG_DEFINE_STUB(getParamTypeWithModeWrapper, (ASTBuilder*, ParamInfo const&), Type*)
SLANG_DEFINE_STUB(getParamTypeWithModeWrapper, (ASTBuilder*, Type*, ParamPassingMode), Type*)
SLANG_DEFINE_STUB(_getTypeNestingDiagnosticPosForDecl, (Decl*), SourceLoc)
SLANG_DEFINE_STUB(Module::_collectShaderParams, (DiagnosticSink*), void)
SLANG_DEFINE_STUB(Module::getRequirementCount, (), Index)
SLANG_DEFINE_STUB(Module::getRequirement, (Index), RefPtr<ComponentType>)
SLANG_DEFINE_STUB(Module::acceptVisitor, (ComponentTypeVisitor*, SpecializationInfo*), void)
SLANG_DEFINE_STUB(EntryPoint::_collectShaderParams, (), void)
SLANG_DEFINE_STUB(fillRequirements, (ComponentType*), RefPtr<ComponentType>)
SLANG_DEFINE_STUB(
    resolveStageOfProfileWithEntryPoint,
    (Profile&, CompilerOptionSet&, const List<RefPtr<TargetRequest>>&, FuncDecl*, DiagnosticSink*),
    bool)
SLANG_DEFINE_STUB(ComponentType::_getOrCreateScopeForLegacyLookup, (ASTBuilder*), Scope*)

// No header declares `isDeclKeyword()`: the language server defines it, and the
// documentation writer declares it for itself in `slang-doc-markdown-writer.cpp`. The
// signature of this stub repeats that declaration, and the C++ compiler does not compare
// the two, because this file cannot include the declaration.
SLANG_DEFINE_STUB(isDeclKeyword, (const UnownedStringSlice&), bool)

//
// ## Functions to Separate from the Checker
//

SLANG_DEFINE_STUB(
    getDefaultSubstitutionArgs,
    (ASTBuilder*, SemanticsVisitor*, GenericDecl*),
    List<Val*>)
SLANG_DEFINE_STUB(getTypeForDeclRef, (ASTBuilder*, DeclRef<Decl>, SourceLoc), QualType)

//
// ## Compiling a Module from Source Code
//

// The common objects also call `preprocessSource()` when they parse a string during
// composition, so this stub needs the change of the group "Checking During Composition" as
// well as the change of this group.
SLANG_DEFINE_STUB(
    preprocessSource,
    (SourceFile*,
     DiagnosticSink*,
     IncludeSystem*,
     Dictionary<String, String> const&,
     Linkage*,
     TokenPool*,
     SourceLanguageDirective&,
     SlangLanguageVersion&,
     PreprocessorHandler*),
    TokenList)
SLANG_DEFINE_STUB(findMacroValue, (Preprocessor*, char const*, String&, SourceLoc&), Result)
SLANG_DEFINE_STUB(PreprocessorHandler::handleEndOfTranslationUnit, (Preprocessor*), void)
SLANG_DEFINE_STUB(PreprocessorHandler::handleFileDependency, (SourceFile*), void)
SLANG_DEFINE_STUB(
    parseSourceFile,
    (ASTBuilder*,
     TranslationUnitRequest*,
     SourceLanguage,
     TokenSpan const&,
     DiagnosticSink*,
     Scope*,
     ContainerDecl*),
    void)
SLANG_DEFINE_STUB(checkTranslationUnit, (TranslationUnitRequest*, LoadedModuleDictionary&), void)
SLANG_DEFINE_STUB(
    generateIRForTranslationUnit,
    (ASTBuilder*, TranslationUnitRequest*),
    RefPtr<IRModule>)

//
// ## Assembling the Program of a Compile Request
//

SLANG_DEFINE_STUB(FrontEndCompileRequest::checkEntryPoints, (), void)
SLANG_DEFINE_STUB(
    createUnspecializedGlobalComponentType,
    (FrontEndCompileRequest*),
    RefPtr<ComponentType>)
SLANG_DEFINE_STUB(
    createUnspecializedGlobalAndEntryPointsComponentType,
    (FrontEndCompileRequest*, List<RefPtr<ComponentType>>&),
    RefPtr<ComponentType>)
SLANG_DEFINE_STUB(
    createSpecializedGlobalComponentType,
    (EndToEndCompileRequest*),
    RefPtr<ComponentType>)
SLANG_DEFINE_STUB(
    createSpecializedGlobalAndEntryPointsComponentType,
    (EndToEndCompileRequest*, List<RefPtr<ComponentType>>&),
    RefPtr<ComponentType>)

//
// ## Reading a Serialized AST
//

SLANG_DEFINE_STUB(parseSimpleSyntax, (Parser*, void*), NodeBase*)

//
// ## Finding and Validating Entry Points
//

SLANG_DEFINE_STUB(findAndValidateEntryPoint, (FrontEndEntryPointRequest*), RefPtr<EntryPoint>)
SLANG_DEFINE_STUB(validateEntryPoint, (EntryPoint*, DiagnosticSink*), void)

//
// ## Checking During Composition
//

SLANG_DEFINE_STUB(
    parseTermFromSourceFile,
    (ASTBuilder*, TokenSpan const&, DiagnosticSink*, Scope*, NamePool*, SourceLanguage),
    Expr*)
SLANG_DEFINE_STUB(SemanticsVisitor::isSubtype, (Type*, Type*, IsSubTypeOptions), SubtypeWitness*)
SLANG_DEFINE_STUB(SemanticsVisitor::CheckTerm, (Expr*), Expr*)
SLANG_DEFINE_STUB(
    SemanticsVisitor::maybeResolveOverloadedExpr,
    (Expr*, LookupMask, Type*, DiagnosticSink*),
    Expr*)
SLANG_DEFINE_STUB(SemanticsVisitor::TranslateTypeNode, (Expr*), Type*)
SLANG_DEFINE_STUB(SemanticsVisitor::tryCoerceToProperType, (TypeExp const&), TypeExp)
SLANG_DEFINE_STUB(SemanticsVisitor::CheckInvokeExprWithCheckedOperands, (InvokeExpr*), Expr*)
SLANG_DEFINE_STUB(SemanticsVisitor::checkGenericAppWithCheckedArgs, (GenericAppExpr*), Expr*)
SLANG_DEFINE_STUB(SemanticsVisitor::getConstantBufferType, (Type*, Type*), Type*)
SLANG_DEFINE_STUB(Linkage::specializeType, (Type*, Int, Type* const*, DiagnosticSink*), Type*)
SLANG_DEFINE_STUB(
    Module::_validateSpecializationArgsImpl,
    (SpecializationArg const*, Index, Index&, DiagnosticSink*),
    RefPtr<ComponentType::SpecializationInfo>)
SLANG_DEFINE_STUB(
    EntryPoint::_validateSpecializationArgsImpl,
    (SpecializationArg const*, Index, Index&, DiagnosticSink*),
    RefPtr<ComponentType::SpecializationInfo>)

//
// ## Lowering During Composition
//

SLANG_DEFINE_STUB(
    generateIRForSpecializedComponentType,
    (SpecializedComponentType*, DiagnosticSink*),
    RefPtr<IRModule>)
SLANG_DEFINE_STUB(
    generateIRForTypeConformance,
    (TypeConformance*, Int, DiagnosticSink*),
    RefPtr<IRModule>)
SLANG_DEFINE_STUB(TargetProgram::getOrCreateIRModuleForLayout, (DiagnosticSink*), RefPtr<IRModule>)
SLANG_DEFINE_STUB(TargetProgram::createIRModuleForLayout, (DiagnosticSink*), RefPtr<IRModule>)

#undef SLANG_DEFINE_STUB

} // namespace Slang
