//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <variant>

#include "./tokenize.hpp"

#ifndef OXYGEN_PARSER_HPP
#define OXYGEN_PARSER_HPP

namespace node {

    struct Include {
        Token ident;
    };

    struct ExprIntLit {
        Token int_lit;
    };

    struct ExprIdent {
        Token ident;
    };

    struct Expr {
        std::variant<ExprIntLit, ExprIdent> varExpr;
    };

    struct StmtExit {
        Expr expr;
    };

    struct StmtLet {
        Token ident;
        Expr expr;
    };

    struct Stmt {
        std::variant<StmtExit, StmtLet> varStmt;
    };

    struct Program {
        std::vector<Stmt> stmts;
    };

}

class Parser {
public:
    inline explicit Parser(const std::vector<Token>& tokens)
        : _tokens(std::move(tokens)) {}


    std::optional<node::Expr> parseExpr() {
        if (peekToken().has_value() && peekToken().value().type == TokenType::t_int_lit) { //|| peekToken().value().type == TokenType::inc
            return node::Expr{
                .varExpr = node::ExprIntLit{.int_lit = consumeToken()}
            };
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident) {
            return node::Expr{
                .varExpr = node::ExprIdent{.ident = consumeToken()}
            };
        }
        else {
            return {};
        }
    }

    std::optional<node::Stmt> parseStmt() {
        //Exit statement
        if (peekToken().has_value() && peekToken().value().type == TokenType::t_exit && peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_openParen) {
            consumeToken();
            consumeToken();
            //Check for "exit("
            node::StmtExit stmtExit;
            //Eval expression inside exit eg "exit(x);"
            if (auto nodeExpr = parseExpr()) {
                stmtExit = node::StmtExit{.expr = nodeExpr.value()};
            }
            if (peekToken().has_value() && peekToken().value().type == TokenType::t_closeParen) {
                consumeToken();
            }
            //Syntax error checking
            else {
                std::cerr << "Expected ')' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            if (peekToken().has_value() && peekToken().value().type == TokenType::t_semi) {
                consumeToken();
            }
            else {
                std::cerr << "Expected ';' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            if (peekToken(1).has_value() && peekToken(1).value().type != TokenType::t_openParen) {
                std::cerr << "Expected '(' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            return node::Stmt{.varStmt = stmtExit};
        }
        //Let Statement
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_let) {
                if (peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_ident) {
                    if (peekToken(2).has_value() && peekToken(2).value().type == TokenType::t_equal) {
                        //Only allow code like "let x ="
                        consumeToken();
                        auto stmtLet = node::StmtLet{
                            //Sets var identifier eg "x"
                            .ident = consumeToken()
                        };
                        consumeToken();
                        //Evaluates let expression eg let x = 5;
                        if (auto nodeExpr = parseExpr()) {
                            stmtLet.expr = nodeExpr.value();
                        }
                        //Syntax error checking
                        else {
                            std::cerr << "Invalid expression on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                            exit(EXIT_FAILURE);
                        }
                        if (peekToken().has_value() && peekToken().value().type == TokenType::t_semi) {
                            consumeToken();
                        }
                        else {
                            std::cerr << "Expected ';' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                            exit(EXIT_FAILURE);
                        }
                        return node::Stmt{.varStmt = stmtLet};
                    }
                }
        }
        return {};
    }


    std::optional<node::Program> parseProgram() {
        node::Program program;
        while (peekToken().has_value()) {
            if (auto stmt = parseStmt()) {
                program.stmts.push_back(stmt.value());
            }
            else {
                std::cerr << "Invalid Statement in file: " << peekToken().value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }
        return program;
    }

private:
    [[nodiscard]] inline std::optional<Token> peekToken(int offset = 0) const {
        if (_cIndex + offset >= _tokens.size()) {
            return {};
        }
        else {
            return _tokens.at(_cIndex + offset);
        }
    }

    inline Token consumeToken() {
        return _tokens.at(_cIndex++);
    }

    const std::vector<Token>& _tokens;
    size_t _cIndex = 0;
};

#endif //OXYGEN_PARSER_HPP
