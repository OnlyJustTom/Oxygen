//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <algorithm>
#include <cassert>
#include <map>
#include <utility>

#include "./parser.hpp"

#ifndef OXYGEN_CODEGEN_HPP
#define OXYGEN_CODEGEN_HPP

class CodeGen {
public:
    explicit inline CodeGen(node::Program prog)
        : _prog(std::move(prog)) {}

    void genTerm(const node::Term* term) {
        struct TermVisitor {
            CodeGen* gen;
            void operator()(const node::TermIntLit* termIntLit) const {
                gen->_asmStr << "     mov rax, " << termIntLit->int_lit.value.value() << "\n";
                gen->push("rax");
            }

            void operator()(const node::TermIdent* termIdent) const {
                if (!termIdent->ident.value.has_value()) {
                    std::cerr << "Identifier is missing value\n";
                    exit(EXIT_FAILURE);
                }
                const ResolvedIdent resolved = CodeGen::decodeQualifiedIdentifier(
                    termIdent->ident.value.value(),
                    termIdent->ident._namespace
                );
                auto iter = std::find_if(gen->_vars.cbegin(), gen->_vars.cend(), [&](const Var& var) {
                    return var.name == resolved.name && var._namespace == resolved.ns;
                });
                if (iter == gen->_vars.cend()) {
                    std::cerr << "Identifier: "
                    << CodeGen::composeQualifiedIdentifier(resolved.ns, resolved.name)
                              << " is not declared\n";
                    exit(EXIT_FAILURE);
                }
                const auto& var = (*iter);
                std::stringstream offset;
                offset << "QWORD [rsp + " << (gen->_stackSize - var.stackLocation - 1) * 8 << "]";
                gen->push(offset.str());
            }

            void operator()(const node::TermParen* termParen) const {
                gen->genExpr(termParen->expr);
            }

            void operator()(const node::TermNamespace* termNamespace) const {
                std::string namespaceStr = CodeGen::resolveNamespace(termNamespace->ns, termNamespace->ns->lhs._namespace);
                const ResolvedIdent resolved = CodeGen::decodeQualifiedIdentifier(
                    namespaceStr,
                    termNamespace->ns->lhs._namespace
                );
                auto iter = std::find_if(gen->_vars.cbegin(), gen->_vars.cend(), [&](const Var& var) {
                    return var.name == resolved.name && var._namespace == resolved.ns;
                });
                if (iter == gen->_vars.cend()) {
                    std::cerr << "Identifier: "
                              << CodeGen::composeQualifiedIdentifier(resolved.ns, resolved.name)
                              << " is not declared\n";
                    exit(EXIT_FAILURE);
                }
                const auto& var = (*iter);
                std::stringstream offset;
                offset << "QWORD [rsp + " << (gen->_stackSize - var.stackLocation - 1) * 8 << "]";
                gen->push(offset.str());
            }
        };
        TermVisitor visitor{.gen = this};
        std::visit(visitor, term->varTerm);
    }

    void genBinaryExpr(const node::BinaryExpr* binExpr) {
        struct BinaryExprVisitor {
            CodeGen* gen;
            void operator()(const node::BinaryExprAdd* binExprAdd) const {
                gen->genExpr(binExprAdd->rhs);
                gen->genExpr(binExprAdd->lhs);

                gen->pop("rax");
                gen->pop("rbx");
                gen->_asmStr << "     add rax, rbx\n";
                gen->push("rax");
            }

            void operator()(const node::BinaryExprMul* binExprMul) const {
                gen->genExpr(binExprMul->rhs);
                gen->genExpr(binExprMul->lhs);

                gen->pop("rax");
                gen->pop("rbx");
                gen->_asmStr << "     imul rax, rbx\n";
                gen->push("rax");
            }

            void operator()(const node::BinaryExprSub* binExprSub) const {
                gen->genExpr(binExprSub->rhs);
                gen->genExpr(binExprSub->lhs);

                gen->pop("rax");
                gen->pop("rbx");
                gen->_asmStr << "     sub rax, rbx\n";
                gen->push("rax");
            }

            void operator()(const node::BinaryExprDiv* binExprDiv) const {
                gen->genExpr(binExprDiv->rhs);
                gen->genExpr(binExprDiv->lhs);

                gen->pop("rax");
                gen->pop("rbx");
                gen->_asmStr << "     div rbx\n";
                gen->push("rax");
            }
        };

        BinaryExprVisitor visitor{.gen = this};
        std::visit(visitor, binExpr->varBinaryExpr);
    }

    void genExpr(const node::Expr* expr) {
        struct ExprVisitor {
            CodeGen* gen;
            void operator()(const node::Term* term) const {
                gen->genTerm(term);
            }

            void operator()(const node::BinaryExpr* exprBin) const {
                gen->genBinaryExpr(exprBin);
            }
        };

        ExprVisitor visitor{.gen = this};
        std::visit(visitor, expr->varExpr);
    }

    void genScope(const node::Scope* scope) {
        beginScope();
        for (const node::Stmt* stmt : scope->stmts) {
            genStmt(stmt);
        }
        endScope();
    }

    void genIfPred(const node::IfPred* ifPred, const std::string& continueProgramLabel) {
        struct predVisitor {
            CodeGen* gen;
            const std::string& continueProgramLabel;
            void operator()(const node::IfPredElIf* elifPred) const {
                gen->genExpr(elifPred->expr);
                gen->pop("rax");
                std::string elifStmtTrueLabel = gen->createLabel();
                gen->_asmStr << "     test rax, rax\n";
                gen->_asmStr << "     jnz " << elifStmtTrueLabel << "\n"; //Elif is True therefore jump to label
                if (elifPred->_IfPred.has_value()) { //If not true then check for next elif or else
                    gen->genIfPred(elifPred->_IfPred.value(), continueProgramLabel);
                }
                gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //if not true then jump to end of if statement or else statement
                gen->_asmStr << elifStmtTrueLabel << ":\n";
                gen->genScope(elifPred->scope);
                gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //Jump to end of if statement to continue execution

            }

            void operator()(const node::IfPredElse* elsePred) const {
                //gen->_asmStr << endLabel << ":\n";
                gen->genScope(elsePred->scope);
            }
        };

        predVisitor visitor{.gen = this, .continueProgramLabel = continueProgramLabel};
        std::visit(visitor, ifPred->varIfPred);
    }

    void genStmt(const node::Stmt* stmt) {

        struct StmtVisitor {
            CodeGen* gen;
            void operator()(const node::StmtExit* stmtExit) const {

                gen->genExpr(stmtExit->expr);

                gen->_asmStr << "     mov rax, 60\n";
                gen->pop("rdi");
                gen->_asmStr << "     syscall\n";

            }

            void operator()(const node::StmtLet* stmtLet) const {
                if (!stmtLet->ident.value.has_value()) {
                    std::cerr << "Identifier is missing value\n";
                    exit(EXIT_FAILURE);
                }
                const ResolvedIdent declared = CodeGen::decodeQualifiedIdentifier(
                    stmtLet->ident.value.value(),
                    stmtLet->ident._namespace
                );
                auto iter = std::find_if(gen->_vars.cbegin(), gen->_vars.cend(), [&](const Var& var) {
                    return var.name == declared.name && var._namespace == declared.ns;
                });
                if (iter != gen->_vars.cend()) {
                    std::cerr << "Identifier: "
                              << CodeGen::composeQualifiedIdentifier(declared.ns, declared.name)
                              << " is already defined\n";
                    exit(EXIT_FAILURE);
                }
                gen->_vars.push_back({
                    .name = declared.name,
                    .stackLocation = gen->_stackSize,
                    ._namespace = declared.ns
                });
                gen->genExpr(stmtLet->expr);
            }

            void operator()(const node::StmtAssign* stmtAssign) const {
                if (!stmtAssign->ident.value.has_value()) {
                    std::cerr << "Identifier is missing value\n";
                    exit(EXIT_FAILURE);
                }
                const ResolvedIdent target = CodeGen::decodeQualifiedIdentifier(
                    stmtAssign->ident.value.value(),
                    stmtAssign->ident._namespace
                );
                auto iter = std::find_if(gen->_vars.cbegin(), gen->_vars.cend(), [&](const Var& var) {
                    return var.name == target.name && var._namespace == target.ns;
                });
                if (iter == gen->_vars.cend()) {
                    std::cerr << "Identifier: "
                              << CodeGen::composeQualifiedIdentifier(target.ns, target.name)
                              << " is not declared\n";
                    exit(EXIT_FAILURE);
                }
                gen->genExpr(stmtAssign->expr); // result pushed, _stackSize++
                gen->pop("rax");                // _stackSize back to normal
                gen->_asmStr << "     mov [rsp + "
                             << (gen->_stackSize - iter->stackLocation - 1) * 8
                             << "], rax\n";
            }

            void operator()(const node::Scope* stmtScope) const {
                gen->genScope(stmtScope);
            }

            void operator()(const node::StmtIf* stmtIf) const {
                gen->genExpr(stmtIf->expr);
                gen->pop("rax");
                std::string ifStmtTrueLabel = gen->createLabel();
                std::string continueProgramLabel = gen->createLabel(); //End label that you jump to continue execution
                gen->_asmStr << "     test rax, rax\n";
                gen->_asmStr << "     jnz " << ifStmtTrueLabel << "\n"; //Not zero therefore true then jump to ifStmtTrueLabel
                if (stmtIf->_IfPred.has_value()) {
                    gen->genIfPred(stmtIf->_IfPred.value(), continueProgramLabel);
                }
                gen->_asmStr << ifStmtTrueLabel << ":\n";
                gen->genScope(stmtIf->scope);
                gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //Jump to end of IF statement to continue execution
                gen->_asmStr << continueProgramLabel << ":\n";
            }
        };

        StmtVisitor visitor{.gen = this};
        std::visit(visitor, stmt->varStmt);

    }


    [[nodiscard]] std::string genProg() {

        _asmStr << "global _start\n_start:\n";

        for (const node::Stmt* stmt : _prog.stmts) {
            genStmt(stmt);
        }

        _asmStr << "     mov rax, 60\n";
        _asmStr << "     mov rdi, 0 \n";
        _asmStr << "     syscall\n";
        return _asmStr.str();
    }

private:
    struct ResolvedIdent {
        std::string ns;
        std::string name;
    };

    static std::string composeQualifiedIdentifier(const std::string& ns, const std::string& name) {
        if (ns.empty()) {
            return name;
        }
        return ns + "/" + name;
    }

    static ResolvedIdent decodeQualifiedIdentifier(const std::string& qualifiedIdent, const std::string& fallbackNamespace) {
        const size_t lastSlash = qualifiedIdent.find_last_of('/');
        if (lastSlash == std::string::npos) {
            return ResolvedIdent{.ns = fallbackNamespace, .name = qualifiedIdent};
        }
        return ResolvedIdent{
            .ns = qualifiedIdent.substr(0, lastSlash),
            .name = qualifiedIdent.substr(lastSlash + 1)
        };
    }


    void push(const std::string& reg) {
        _asmStr << "     push " << reg << "\n";
        _stackSize++;
    }

    void pop(const std::string& reg) {
        _asmStr << "     pop " << reg << "\n";
        _stackSize--;
    }

    void beginScope() {
        _scopes.push_back(_vars.size());
    }

    void endScope() {
        size_t popCount = _vars.size() - _scopes.back();
        _asmStr << "     add rsp , " << popCount * 8 << "\n";
        _stackSize -= popCount;
        for (size_t i = 0; i < popCount; ++i) {
            _vars.pop_back();
        }
        _scopes.pop_back();
    }

    std::string createLabel() {
        return "label_" + std::to_string(_labelCounter++);
    }

    static std::string resolveNamespace(const node::Namespace* ns, const std::string& baseNamespace) {
        if (!ns->lhs.value.has_value()) {
            std::cerr << "Namespace lhs is missing identifier value\n";
            exit(EXIT_FAILURE);
        }
        std::string res;
        if (ns->lhs.value.value() == baseNamespace) {
            res += ns->lhs.value.value();
        }
        else {
            res += baseNamespace + "/" + ns->lhs.value.value();
        }
        struct namespaceVisitor {
            std::string& res;
            void operator()(const node::Namespace* ns) const {
                res += "/" + ns->lhs.value.value();
                std::visit(*this, ns->rhs);
            }

            void operator()(const Token& ident) const {
                res += "/" + ident.value.value();
            }
        };
        namespaceVisitor visitor{.res = res};
        std::visit(visitor, ns->rhs);
        return res;
    }

    struct Var {
        std::string name;
        size_t stackLocation;
        std::string _namespace;
    };

    const node::Program _prog;
    std::stringstream _asmStr;
    size_t _stackSize = 0;
    std::vector<Var> _vars = {};
    std::vector<size_t> _scopes = {};
    int _labelCounter = 0;
};

#endif //OXYGEN_CODEGEN_HPP
