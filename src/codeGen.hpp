//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <unordered_map>
#include <utility>

#include "./parser.hpp"

#ifndef OXYGEN_CODEGEN_HPP
#define OXYGEN_CODEGEN_HPP

class CodeGen {
public:
    explicit inline CodeGen(node::Program prog)
        : _prog(std::move(prog)) {}

    void genExpr(const node::Expr& expr) {
        struct ExprVisitor {
            CodeGen* gen;
            void operator()(const node::ExprIntLit& exprIntLit) const {
                gen->_asmStr << "     mov rax, " << exprIntLit.int_lit.value.value() << "\n";
                gen->push("rax");
            }

            void operator()(const node::ExprIdent& exprIdent) const {
                if (!gen->_vars.contains(exprIdent.ident.value.value())) {
                    std::cerr << "Identifier: " << exprIdent.ident.value.value() << " is not declared\n";
                    exit(EXIT_FAILURE);
                }
                const auto& var = gen->_vars.at(exprIdent.ident.value.value());
                std::stringstream offset;
                offset << "QWORD [rsp + " << (gen->_stackSize - var.stackLocation - 1) * 8 << "]";
                gen->push(offset.str());
            }
        };

        ExprVisitor visitor{.gen = this};
        std::visit(visitor, expr.varExpr);
    }

    void genStmt(const node::Stmt& stmt) {

        struct StmtVisitor {
            CodeGen* gen;
            void operator()(const node::StmtExit& stmtExit) const {

                gen->genExpr(stmtExit.expr);

                gen->_asmStr << "     mov rax, 60\n";
                gen->pop("rdi");
                gen->_asmStr << "     syscall\n";

            }

            void operator()(const node::StmtLet& stmtLet) const {
                if (gen->_vars.contains(stmtLet.ident.value.value())) {
                    std::cerr << "Identifier: " << stmtLet.ident.value.value() << " is already defined\n";
                    exit(EXIT_FAILURE);
                }
                gen->_vars.insert({stmtLet.ident.value.value(), Var{.stackLocation = gen->_stackSize}});
                gen->genExpr(stmtLet.expr);
            }
        };

        StmtVisitor visitor{.gen = this};
        std::visit(visitor, stmt.varStmt);

    }


    [[nodiscard]] std::string genProg() {

        _asmStr << "global _start\n_start:\n";

        for (const node::Stmt& stmt : _prog.stmts) {
            genStmt(stmt);
        }

        _asmStr << "     mov rax, 60\n";
        _asmStr << "     mov rdi, 0 \n";
        _asmStr << "     syscall\n";
        return _asmStr.str();
    }

private:

    void push(const std::string& reg) {
        _asmStr << "     push " << reg << "\n";
        _stackSize++;
    }

    void pop(const std::string& reg) {
        _asmStr << "     pop " << reg << "\n";
        _stackSize--;
    }

    struct Var {
        size_t stackLocation;
    };

    const node::Program _prog;
    std::stringstream _asmStr;
    size_t _stackSize = 0;
    std::unordered_map<std::string, Var> _vars = {};
};

#endif //OXYGEN_CODEGEN_HPP
