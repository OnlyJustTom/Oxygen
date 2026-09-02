//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <memory>
#include <variant>

#include "./tokenize.hpp"
#include "arenaAlloc.hpp"

#ifndef OXYGEN_PARSER_HPP
#define OXYGEN_PARSER_HPP

namespace node {

    struct BinaryExpr;
    struct Expr;
    struct Namespace;

    struct TermIntLit {
        Token int_lit;
    };

    struct TermIdent {
        Token ident;
    };

    struct TermParen {
        Expr* expr;
    };

    struct TermNamespace {
        Namespace* ns;
    };

    struct Term {
        std::variant<TermIntLit*, TermIdent*, TermParen*, TermNamespace*> varTerm;
    };

    struct Expr {
        std::variant<Term*, BinaryExpr*> varExpr;
    };

    struct BinaryExprAdd {
        Expr* lhs;
        Expr* rhs;
    };

    struct BinaryExprSub {
        Expr* lhs;
        Expr* rhs;
    };

    struct BinaryExprMul {
        Expr* lhs;
        Expr* rhs;
    };

    struct BinaryExprDiv {
        Expr* lhs;
        Expr* rhs;
    };

    struct BinaryExpr {
        std::variant<BinaryExprAdd*, BinaryExprMul*, BinaryExprSub*, BinaryExprDiv*> varBinaryExpr;
    };

    struct StmtExit {
        Expr* expr;
    };

    struct StmtLet {
        Token ident;
        Expr* expr;
    };

    struct StmtAssign {
        Token ident;
        Expr* expr;
    };

    struct Stmt;

    struct Namespace {
        Token lhs;
        std::variant<Token, Namespace*> rhs;
    };

    struct Scope {
        std::vector<Stmt*> stmts;
    };

    struct IfPred;

    struct StmtIf {
        Expr* expr;
        Scope* scope;
        std::optional<IfPred*> _IfPred;
    };

    struct IfPredElIf {
        Expr* expr;
        Scope* scope;
        std::optional<IfPred*> _IfPred;
    };

    struct IfPredElse {
        Scope* scope;
    };

    //TODO: Use using varient instead of struct
    struct IfPred {
        std::variant<IfPredElIf*, IfPredElse*> varIfPred;
    };

    struct Stmt {
        std::variant<StmtExit*, StmtLet*, StmtAssign*, Scope*, StmtIf*> varStmt;
    };
    struct Program {
        std::vector<Stmt*> stmts;
    };

    struct Function {
        Token ident;
        std::vector<Term> params;
        Scope* scope;
    };



}

class Parser {
public:
    inline explicit Parser(const std::vector<Token>& tokens)
        : _tokens(std::move(tokens)), _alloc(1024 * 1024 * 4) {
    }

    node::Namespace* parseNamespace(const Token& lhs) {
        auto nsNode = _alloc.alloc<node::Namespace>();
        nsNode->lhs = lhs;

        tryConsumeToken(TokenType::t_namespaceExplr, "Expected '::' in namespace expression");
        Token rhsIdent = tryConsumeToken(TokenType::t_ident, "Expected identifier after '::'").value();

        if (peekToken().has_value() && peekToken()->type == TokenType::t_namespaceExplr) {
            nsNode->rhs = parseNamespace(rhsIdent);
        }
        else {
            nsNode->rhs = rhsIdent;
        }
        return nsNode;
    }

    std::optional<node::Term*> parseTerm() {
        if (auto intLit = tryConsumeToken(TokenType::t_int_lit)) {//Is token an int literal
            auto nodeTermIntLit = _alloc.alloc<node::TermIntLit>(); //Create int lit expression token on the heap
            nodeTermIntLit->int_lit = intLit.value(); //Assign int literal value
            auto expr = _alloc.alloc<node::Term>(); //Same for the expression node
            expr->varTerm = nodeTermIntLit;
            return expr;
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident &&
                 peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_namespaceExplr) {
            auto termNamespace = _alloc.alloc<node::TermNamespace>();
            Token lhs = consumeToken();
            termNamespace->ns = parseNamespace(lhs);
            auto expr = _alloc.alloc<node::Term>();
            expr->varTerm = termNamespace;
            return expr;
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident) {//Is token an identifier
            auto nodeTermIdent = _alloc.alloc<node::TermIdent>();
            nodeTermIdent->ident = qualifyCurrentNamespaceIdentifier(consumeToken());
            auto expr = _alloc.alloc<node::Term>();
            expr->varTerm = nodeTermIdent;
            return expr;
        }
        else if (auto openParen = tryConsumeToken(TokenType::t_openParen)) {//Is token an open paren
            auto expr = parseExpr(); //Run precedence climb on interior expression
            if (!expr.has_value()) {
                std::cerr << "Invalid expression in parentheses on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after expression in parentheses");
            auto termParen = _alloc.alloc<node::TermParen>();
            termParen->expr = expr.value(); //Create a termParen node and assign the interior expression to it
            auto term = _alloc.alloc<node::Term>(); //Create a term node and assign the termParen to it
            term->varTerm = termParen;
            return term;
        }
        else {
            return {};
        }
    }


    std::optional<node::Expr*> parseExpr(int minPrecedence = 0) {
        auto term = parseTerm();
        if (!term.has_value()) {
            return {};
        }

        auto exprLhs = _alloc.alloc<node::Expr>();
        exprLhs->varExpr = term.value();


        //Precedence Climbing Parser for binary expressions
        while (true) {
            std::optional<Token> currentToken = peekToken();
            std::optional<int> precedence;
            if (currentToken.has_value()) {
                precedence = binaryPrecedence(currentToken->type);
                if (!precedence.has_value() || precedence < minPrecedence) {
                    break;
                }
            }
            else {
                break;
            }
            Token op = consumeToken();
            int nextMinPrecedence = precedence.value() + 1;
            auto exprRhs = parseExpr(nextMinPrecedence);
            if (!exprRhs.has_value()) {
                std::cerr << "Invalid expression on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }

            auto expr = _alloc.alloc<node::BinaryExpr>();
            auto exprLhs2 = _alloc.alloc<node::Expr>();
            if (op.type == TokenType::t_plus) {
                auto add = _alloc.alloc<node::BinaryExprAdd>();
                exprLhs2->varExpr = exprLhs->varExpr;
                add->lhs = exprLhs2;
                add->rhs = exprRhs.value();
                expr->varBinaryExpr = add;
            }
            else if (op.type == TokenType::t_minus) {
                auto sub = _alloc.alloc<node::BinaryExprSub>();
                exprLhs2->varExpr = exprLhs->varExpr;
                sub->lhs = exprLhs2;
                sub->rhs = exprRhs.value();
                expr->varBinaryExpr = sub;
            }
            else if (op.type == TokenType::t_mult) {
                auto multi = _alloc.alloc<node::BinaryExprMul>();
                exprLhs2->varExpr = exprLhs->varExpr;
                multi->lhs = exprLhs2;
                multi->rhs = exprRhs.value();
                expr->varBinaryExpr = multi;
            }
            else if (op.type == TokenType::t_div) {
                auto div = _alloc.alloc<node::BinaryExprDiv>();
                exprLhs2->varExpr = exprLhs->varExpr;
                div->lhs = exprLhs2;
                div->rhs = exprRhs.value();
                expr->varBinaryExpr = div;
            }

            exprLhs->varExpr = expr;
        }
        return exprLhs;
    }

    std::optional<node::Scope*> parseScope() {
        if (!tryConsumeToken(TokenType::t_scpeEntr).has_value()) {
            return {};
        }

        auto stmtScope = _alloc.alloc<node::Scope>();
        while (peekToken().has_value() && peekToken()->type != TokenType::t_scopeExit) {
            if (auto stmt = parseStmt()) {
                stmtScope->stmts.push_back(stmt.value());
            }
            else {
                std::cerr << "Invalid statement in scope on line: "
                          << peekToken().value().lineNum
                          << " in file " << peekToken().value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }

        tryConsumeToken(TokenType::t_scopeExit, "Expected '}' after scope");
        return stmtScope;
    }

    std::optional<node::IfPred*> parseIfPred() {
        if (tryConsumeToken(TokenType::t_elif)) {
            tryConsumeToken(TokenType::t_openParen, "Expected '(' after 'elif'");
            auto const elifPred = _alloc.alloc<node::IfPredElIf>();
            if (auto const expr = parseExpr()) {
                elifPred->expr = expr.value();
            }
            else {
                std::cerr << "Invalid expression in 'elif' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after 'elif' expression");
            if (const auto scope = parseScope()) {
                elifPred->scope = scope.value();
            }
            else {
                std::cerr << "Invalid scope in 'elif' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            elifPred->_IfPred = parseIfPred(); //Recursively parse all elif and else blocks
            auto ifPred = _alloc.alloc<node::IfPred>();
            ifPred->varIfPred = elifPred;
            return ifPred;
        }
        if (tryConsumeToken(TokenType::t_else)) {
            //tryConsumeToken(TokenType::t_scpeEntr, "Expected '{' after 'else'");
            auto const elsePred = _alloc.alloc<node::IfPredElse>();
            if (const auto scope = parseScope()) {
                elsePred->scope = scope.value();
            }
            else {
                std::cerr << "Invalid scope in 'else' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            auto ifPred = _alloc.alloc<node::IfPred>();
            ifPred->varIfPred = elsePred;
            return ifPred;
        }
        return {};
    }

    std::optional<node::Stmt*> parseStmt() {
        //Exit statement
        if (peekToken().has_value() && peekToken().value().type == TokenType::t_exit && peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_openParen) {
            consumeToken(); //Consume the exit token
            tryConsumeToken(TokenType::t_openParen, "Expected '(' after 'exit'");
            //Check for "exit("
            auto stmtExit = _alloc.alloc<node::StmtExit>();
            //Eval expression inside exit eg "exit(x);"
            if (auto nodeExpr = parseExpr()) {
                stmtExit->expr = nodeExpr.value();
            }
            //Syntax error checking
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after exit expression");
            tryConsumeToken(TokenType::t_semi, "Expected ';' after exit statement");
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtExit;
            return stmt;
        }
        //Let Statement
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_let) {
                if (peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_ident) {
                    if (peekToken(2).has_value() && peekToken(2).value().type == TokenType::t_equal) {
                        //Only allow code like "let x ="
                        consumeToken();

                        auto stmtLet = _alloc.alloc<node::StmtLet>();
                        //Sets var identifier eg "x"
                        stmtLet->ident = consumeToken();
                        stmtLet->ident = qualifyCurrentNamespaceIdentifier(stmtLet->ident);
                        consumeToken();

                        //Evaluates let expression eg let x = 5;
                        if (auto nodeExpr = parseExpr()) {
                            stmtLet->expr = nodeExpr.value();
                        }
                        //Syntax error checking
                        else {
                            std::cerr << "Invalid expression on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                            exit(EXIT_FAILURE);
                        }
                        tryConsumeToken(TokenType::t_semi, "Expected ';' after expression");
                        auto stmt = _alloc.alloc<node::Stmt>();
                        stmt->varStmt = stmtLet;
                        return stmt;
                    }
                }
        }
        else if (peekToken().has_value() && peekToken()->type == TokenType::t_ident &&
                 peekToken(1).has_value() && peekToken(1)->type == TokenType::t_equal) {
            auto stmtAssign = _alloc.alloc<node::StmtAssign>();
            stmtAssign->ident = qualifyCurrentNamespaceIdentifier(consumeToken());
            consumeToken(); // '='
            if (auto expr = parseExpr()) {
                stmtAssign->expr = expr.value();
            }
            else {
                std::cerr << "Invalid expression in assignment on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_semi, "Expected ';' after assignment");
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtAssign;
            return stmt;
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_scpeEntr) {
            if (auto scope = parseScope()) {
                auto stmtScope = _alloc.alloc<node::Stmt>();
                stmtScope->varStmt = scope.value();
                return stmtScope;
            }
            else {
                std::cerr << "Invalid scope on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_if) {
            consumeToken();
            tryConsumeToken(TokenType::t_openParen, "Expected '(' after 'if'");
            auto stmtIf = _alloc.alloc<node::StmtIf>();
            if (auto expr = parseExpr()) {
                stmtIf->expr = expr.value();
            }
            else {
                std::cerr << "Invalid expression in 'if' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after 'if' expression");
            if (auto scope = parseScope()) {
                stmtIf->scope = scope.value();
            }
            else {
                std::cerr << "Invalid scope in 'if' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            stmtIf->_IfPred = parseIfPred();
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtIf;
            return stmt;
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
                std::cerr << "Invalid Statement on line: " << peekToken().value().lineNum << " in file: " << peekToken().value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }
        return program;
    }

private:
    static Token qualifyCurrentNamespaceIdentifier(Token ident) {
        if (!ident.value.has_value()) {
            std::cerr << "Identifier is missing its value on line: " << ident.lineNum << " in file: " << ident.fileName << std::endl;
            exit(EXIT_FAILURE);
        }
        ident.value = ident._namespace + "/" + ident.value.value();
        return ident;
    }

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

    inline std::optional<Token> tryConsumeToken(const TokenType type, const std::string& errMsg) {
        if (peekToken().has_value() && peekToken().value().type == type) {
            return consumeToken();
        }
        else {
            std::cerr << errMsg << " on line: " << peekToken().value().lineNum << " in file: " << peekToken().value().fileName << std::endl;
            exit(EXIT_FAILURE);
        }
    }

    inline std::optional<Token> tryConsumeToken(const TokenType type) {
        if (peekToken().has_value() && peekToken().value().type == type) {
            return consumeToken();
        }
        else {
            return {};
        }
    }

    std::vector<Token> _tokens;
    size_t _cIndex = 0;
    ArenaAlloc _alloc;
};

#endif //OXYGEN_PARSER_HPP
