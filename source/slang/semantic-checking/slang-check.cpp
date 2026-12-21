// slang-check.cpp
#include "slang/semantic-checking/slang-check.h"

// This file provides general facilities related to semantic
// checking that don't cleanly land in one of the more
// specialized `slang-check-*` files.

#include "slang/semantic-checking/slang-check-impl.h"

namespace Slang
{
void checkTranslationUnit(
    TranslationUnitRequest* translationUnit,
    LoadedModuleDictionary& loadedModules)
{
    SLANG_AST_BUILDER_RAII(translationUnit->compileRequest->getLinkage()->getASTBuilder());

    SharedSemanticsContext sharedSemanticsContext(
        translationUnit->compileRequest->getLinkage(),
        translationUnit->getModule(),
        translationUnit->compileRequest->getSink(),
        &loadedModules,
        translationUnit);

    SemanticsDeclVisitorBase visitor((SemanticsContext(&sharedSemanticsContext)));

    // Apply the visitor to do the main semantic
    // checking that is required on all declarations
    // in the translation unit.

    visitor.checkModule(translationUnit->getModuleDecl());

    translationUnit->getModule()->_collectShaderParams(translationUnit->compileRequest->getSink());
}

void SemanticsVisitor::dispatchStmt(Stmt* stmt, SemanticsContext const& context)
{
    SemanticsStmtVisitor visitor(context);
    SLANG_EXCEPTION_TRY
    {
        visitor.dispatch(stmt);
    }
#if SLANG_HAS_EXCEPTIONS
    catch (const AbortCompilationException&)
    {
        throw;
    }
    catch (...)
    {
        getSink()->noteInternalErrorLoc(stmt->loc);
        throw;
    }
#endif
}

Expr* SemanticsVisitor::dispatchExpr(Expr* expr, SemanticsContext const& context)
{
    SemanticsExprVisitor visitor(context);
    SLANG_EXCEPTION_TRY
    {
        return visitor.dispatch(expr);
    }
#if SLANG_HAS_EXCEPTIONS
    catch (const AbortCompilationException&)
    {
        throw;
    }
    catch (...)
    {
        getSink()->noteInternalErrorLoc(expr->loc);
        throw;
    }
#endif
}

ASTBuilder* semanticsVisitorGetASTBuilder(SemanticsVisitor* sv)
{
    return sv->getASTBuilder();
}

} // namespace Slang
