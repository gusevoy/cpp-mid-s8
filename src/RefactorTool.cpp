#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Rewrite/Core/Rewriter.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Refactoring.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/Support/CommandLine.h"

#include <clang/AST/DeclCXX.h>
#include <clang/Basic/SourceLocation.h>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <llvm-20/llvm/Support/raw_ostream.h>
#include <string_view>
#include <unordered_set>

#include "RefactorTool.h"

using namespace clang;
using namespace clang::ast_matchers;
using namespace clang::tooling;

namespace {

const std::string log_filename = "refactor.log";

void log(const SourceManager& SM, SourceLocation loc, std::string_view msg) {
    std::ofstream log_file{log_filename, std::ios::app};
    if (!log_file.is_open()) {
        llvm::errs() << "Warning: Could not open log file for writing\n";
        return;
    }

    auto time = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    log_file << "[" << std::put_time(std::localtime(&time), "%F %T") << "] " << SM.getFilename(loc).str() << ":"
             << SM.getSpellingLineNumber(loc) << ":" << SM.getSpellingColumnNumber(loc) << " - " << msg << "\n";
}

}  // namespace

static llvm::cl::OptionCategory ToolCategory("refactor-tool options");

// Метод run вызывается для каждого совпадения с матчем.
// Мы проверяем тип совпадения по bind-именам и применяем рефакторинг.
void RefactorHandler::run(const MatchFinder::MatchResult& Result) {
    auto& Diag = Result.Context->getDiagnostics();
    auto& SM = *Result.SourceManager;  // Получаем SourceManager для проверки isInMainFile

    if (const auto* Dtor = Result.Nodes.getNodeAs<CXXDestructorDecl>("nonVirtualDtor")) {
        handle_nv_dtor(Dtor, Diag, SM);
    }

    if (const auto* Method = Result.Nodes.getNodeAs<CXXMethodDecl>("missingOverride");
        Method && Method->size_overridden_methods() > 0 && !Method->hasAttr<OverrideAttr>()) {
        handle_miss_override(Method, Diag, SM);
    }

    if (const auto* LoopVar = Result.Nodes.getNodeAs<VarDecl>("loopVar")) {
        handle_crange_for(LoopVar, Diag, SM);
    }
}

// todo: необходимо реализовать обработку случая невиртуального деструктора
void RefactorHandler::handle_nv_dtor(const CXXDestructorDecl* Dtor, DiagnosticsEngine& Diag, SourceManager& SM) {
    // Реализуйте Ваш код ниже
    //  const unsigned DiagID = Diag.getCustomDiagID(
    //          DiagnosticsEngine::Remark,
    //          "Объявлен деструктор"
    //      );
    //  Diag.Report(Dtor->getLocation(), DiagID);
    llvm::outs() << "Dtor: " << Dtor->getNameAsString() << "\n";
    Rewrite.InsertTextBefore(Dtor->getLocation(), "virtual ");

    std::stringstream msg;
    msg << "added 'virtual' to destructor declaration of base class " << Dtor->getParent()->getNameAsString();

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "%0");
    Diag.Report(Dtor->getLocation(), DiagID) << msg.str();

    log(SM, Dtor->getLocation(), msg.str());
}

// todo: необходимо реализовать обработку случая отсутствие override
void RefactorHandler::handle_miss_override(const CXXMethodDecl* Method, DiagnosticsEngine& Diag, SourceManager& SM) {
    // Реализуйте Ваш код ниже
    // const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "Объявлен метод");
    // Diag.Report(Method->getLocation(), DiagID);

    int parenthesis_count = 0;
    const char* start = SM.getCharacterData(Method->getLocation());
    const char* pos = start;
    while (*pos != '\0') {
        if (*pos == '(') {
            ++parenthesis_count;
        } else if (*pos == ')') {
            --parenthesis_count;
            if (parenthesis_count == 0) {
                break;
            }
        }
        ++pos;
    }
    if (*pos == '\0') {
        llvm::errs() << "Matching closing parenthesis not found in method declaration.\n";
        return;
    }

    auto loc = Method->getLocation().getLocWithOffset(pos - start);

    Rewrite.InsertTextAfterToken(loc, " override");

    std::stringstream msg;
    msg << "added 'override' attribute to overriden method " << Method->getNameAsString();

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "%0");
    Diag.Report(loc, DiagID) << msg.str();

    log(SM, loc, msg.str());
}

// todo: необходимо реализовать обработку случая отсутствие & в range-for
void RefactorHandler::handle_crange_for(const VarDecl* LoopVar, DiagnosticsEngine& Diag, SourceManager& SM) {
    // Реализуйте Ваш код ниже
    // const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "Объявлена переменная");
    // Diag.Report(LoopVar->getLocation(), DiagID);

    TypeSourceInfo* typeSourceInfo = LoopVar->getTypeSourceInfo();
    if (!typeSourceInfo) {
        llvm::errs() << "Unable to locate type for loop variable.\n";
        return;
    }

    SourceLocation loc = typeSourceInfo->getTypeLoc().getEndLoc();
    Rewrite.InsertTextAfterToken(loc, "&");

    std::stringstream msg;
    msg << "added '&' to const for-loop variable " << LoopVar->getNameAsString();

    const unsigned DiagID = Diag.getCustomDiagID(DiagnosticsEngine::Remark, "%0");
    Diag.Report(loc, DiagID) << msg.str();

    log(SM, loc, msg.str());
}

// todo: ниже необходимо реализовать матчеры для поиска узлов AST
// note: синтаксис написания матчеров точно такой же как и для использования clang-query
/*
    Пример того, как может выглядеть реализация:
    auto AllClassesMatcher()
    {
        return cxxRecordDecl().bind("classDecl");
    }
*/
auto NvDtorMatcher() {
    // todo: замените код ниже, на свою реализацию, необходимо реализовать матчеры для поиска невиртуальных деструкторов
    //  return cxxDestructorDecl().bind("classDecl");

    // clang-format off
    return cxxDestructorDecl(
        isExpansionInMainFile(),
        unless(isImplicit()),
        unless(isVirtual()),
        hasParent(
            cxxRecordDecl(
            ).bind("base")
        ),
        hasAncestor(
            translationUnitDecl(
                hasDescendant(
                    cxxRecordDecl(
                        unless(equalsBoundNode("base")),
                        isDerivedFrom(equalsBoundNode("base"))
                    )
                )
            )
        )
    ).bind("nonVirtualDtor");
    // clang-format on
}

auto NoOverrideMatcher() {
    // todo: замените код ниже, на свою реализацию, необходимо реализовать матчеры для поиска методов без override
    // return cxxMethodDecl().bind("methodDecl");

    // clang-format off
    return cxxMethodDecl(
        isExpansionInMainFile(),
        unless(isImplicit()),
        isOverride(),
        unless(hasAttr(attr::Override)),
        unless(cxxDestructorDecl())
    ).bind("missingOverride");
    // clang-format on
}

auto NoRefConstVarInRangeLoopMatcher() {
    // todo: замените код ниже, на свою реализацию, необходимо реализовать матчеры для поиска range-for без &
    // return varDecl().bind("VarDecl");

    // clang-format off
    return cxxForRangeStmt(
        isExpansionInMainFile(),
        hasLoopVariable(
            varDecl(
                hasType(
                    qualType(
                        isConstQualified(),
                        unless(referenceType()),
                        unless(builtinType())
                    )
                )
            ).bind("loopVar")
        )
    );
    // clang-format on
}

// Конструктор принимает Rewriter для изменения кода.
ComplexConsumer::ComplexConsumer(Rewriter& Rewrite) : Handler(Rewrite) {
    // Создаем MatchFinder и добавляем матчеры.
    Finder.addMatcher(NvDtorMatcher(), &Handler);
    Finder.addMatcher(NoOverrideMatcher(), &Handler);
    Finder.addMatcher(NoRefConstVarInRangeLoopMatcher(), &Handler);
}

// Метод HandleTranslationUnit вызывается для каждого файла.
void ComplexConsumer::HandleTranslationUnit(ASTContext& Context) { Finder.matchAST(Context); }

std::unique_ptr<ASTConsumer> CodeRefactorAction::CreateASTConsumer(CompilerInstance& CI, StringRef file) {
    RewriterForCodeRefactor.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
    return std::make_unique<ComplexConsumer>(RewriterForCodeRefactor);
}

bool CodeRefactorAction::BeginSourceFileAction(CompilerInstance& CI) {
    // Инициализируем Rewriter для рефакторинга.
    RewriterForCodeRefactor.setSourceMgr(CI.getSourceManager(), CI.getLangOpts());
    return true;  // Возвращаем true, чтобы продолжить обработку файла.
}

void CodeRefactorAction::EndSourceFileAction() {
    // Применяем изменения в файле.
    if (RewriterForCodeRefactor.overwriteChangedFiles()) {
        llvm::errs() << "Error applying changes to files.\n";
    }
}

int main(int argc, const char** argv) {
    // Парсер опций: Обрабатывает флаги командной строки, компиляционные базы данных.
    auto ExpectedParser = CommonOptionsParser::create(argc, argv, ToolCategory);
    if (!ExpectedParser) {
        llvm::errs() << ExpectedParser.takeError();
        return 1;
    }
    CommonOptionsParser& OptionsParser = ExpectedParser.get();
    // Создаем ClangTool
    ClangTool Tool(OptionsParser.getCompilations(), OptionsParser.getSourcePathList());
    // Запускаем RefactorAction.
    return Tool.run(newFrontendActionFactory<CodeRefactorAction>().get());
}