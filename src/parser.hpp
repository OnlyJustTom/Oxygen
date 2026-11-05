//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <cassert>
#include <memory>
#include <variant>

#include "./tokenize.hpp"
#include "arenaAlloc.hpp"

#ifndef OXYGEN_PARSER_HPP
#define OXYGEN_PARSER_HPP

namespace node {

    enum class TypeKind {
        Int,
        Int_64,
        Int_32,
        Int_16,
        Int_8,
        /*Float,*/
        Char,
        Bool,
        Unresolved,
        Void,
        Custom,
        Pointer,
    };

    struct Type {
        TypeKind kind;
        //Token ident;
        Type* pointee = nullptr;   // non-null iff kind == TypeKind::Pointer
        bool operator==(const Type &o) const {
            if (kind != o.kind) return false;
            if (kind == TypeKind::Pointer) {
                return pointee && o.pointee && *pointee == *o.pointee;
            }
            return true;
        }
    };

    inline bool isIntegerKind(TypeKind kind) {
        switch (kind) {
            case TypeKind::Int:
            case TypeKind::Int_64:
            case TypeKind::Int_32:
            case TypeKind::Int_16:
            case TypeKind::Int_8:
                return true;
            default:
                return false;
        }
    }

    inline size_t typeKindSize(TypeKind kind) {
        switch (kind) {
            case TypeKind::Int:
            case TypeKind::Int_64:
                return 8;
            case TypeKind::Int_32:
                return 4;
            case TypeKind::Int_16:
                return 2;
            case TypeKind::Int_8:
                return 1;
            case TypeKind::Pointer:
                return 8;
            default:
                std::cerr << "Unknown type kind for size: " << static_cast<int>(kind) << std::endl;
                exit(EXIT_FAILURE);
        }
    }

    inline void integerRangeBounds(TypeKind kind, int64_t& min, int64_t& max) {
        switch (kind) {
            case TypeKind::Int:
            case TypeKind::Int_64:
                min = INT64_MIN;
                max = INT64_MAX;
                break;
            case TypeKind::Int_32:
                min = INT32_MIN;
                max = INT32_MAX;
                break;
            case TypeKind::Int_16:
                min = INT16_MIN;
                max = INT16_MAX;
                break;
            case TypeKind::Int_8:
                min = INT8_MIN;
                max = INT8_MAX;
                break;
            default:
                std::cerr << "Unknown type kind for integer range bounds: " << static_cast<int>(kind) << std::endl;
                exit(EXIT_FAILURE);
        }
    }

    struct integerWidthInfo {
        const char* sizeKeyword;
        const char* reg;

        static inline integerWidthInfo integer_Width_Info(TypeKind kind) {
            switch (kind) {
                case TypeKind::Int:
                case TypeKind::Int_64:
                    return {"QWORD", "rax"};
                case TypeKind::Int_32:
                    return {"DWORD", "eax"};
                case TypeKind::Int_16:
                    return {"WORD", "ax"};
                case TypeKind::Int_8:
                    return {"BYTE", "al"};
                case TypeKind::Pointer:
                    return {"QWORD", "rax"};
                default:
                    std::cerr << "Unknown type kind for integer width info: " << static_cast<int>(kind) << std::endl;
                    exit(EXIT_FAILURE);
            }
        }
    };

    struct BinaryExpr;
    struct Expr;
    struct Namespace;
    struct Function;
    struct Term;

    struct TermIntLit {
        Token int_lit;
    };

    struct TermCharLit {
        Token char_lit;
    };

    struct TermBoolLit {
        Token bool_lit;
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

    struct TermNegate {
        Term* term;
    };

    struct TermCall {
        Token ident;
        std::vector<Expr*> args;
    };

    // A cast, usable anywhere a value is expected. Two surface syntaxes both build
    // this same node, and both wrap a full Expr (not just a Term) - so the whole
    // trailing/parenthesized expression is what gets cast, e.g. `(int64) x + y`
    // casts `x + y` as a unit, same as `int64(x + y)`:
    //   - C-style prefix:    `(Type) Expr`   e.g. `(int64) x + y`
    //   - Functional-style:  `Type(Expr)`    e.g. `int64(x + y)` (used by std.h)
    // Casts are only allowed between integer widths - enforced by the type
    // checker, not here.
    struct TermCast {
        Type* targetType;
        Expr* expr;
    };

    // `&Term` - address-of. Restricted at typecheck time to a TermIdent/
    // TermNamespace operand (a bare variable read) - not an arbitrary
    // expression, and not even a parenthesized variable (`&(x)` is rejected;
    // write `&x`). Mirrors TermNegate's shape: recurses on Term, not Expr, so
    // it binds to just the next term, same precedence tier as unary `-`.
    struct TermAddressOf {
        Term* term;
    };

    // `*Term` - dereference-as-read. The operand must type-check to a
    // Pointer; the term's resolved type becomes the pointee's type. Same
    // Term-recursing shape as TermAddressOf/TermNegate.
    struct TermDeref {
        Term* term;
    };

    struct Term {
        Type type;
        std::variant<TermIntLit*, TermCharLit*, TermBoolLit*, TermIdent*, TermParen*, TermNamespace*, TermNegate*, TermCall*, TermCast*, TermAddressOf*, TermDeref*> varTerm;
    };

    struct Expr {
        Type type;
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

    struct BinaryExprEquiv {
        Expr* lhs;
        Expr* rhs;
    };

    struct BinaryExpr {
        std::variant<BinaryExprAdd*, BinaryExprMul*, BinaryExprSub*, BinaryExprDiv*, BinaryExprEquiv*> varBinaryExpr;
    };

    struct StmtExit {
        Expr* expr;
    };

    struct StmtLet {
        Token ident;
        std::optional<Type*> annotatedType;
        mutable Type* resolvedType;
        Expr* expr;
    };

    struct StmtAssign {
        Token ident;
        Expr* expr;
    };

    struct StmtReturn {
        std::optional<Expr*> expr;
    };

    struct StmtCall {
        TermCall* term;
    };

    // `*target = expr;` - writes through a pointer. `target` is a
    // pointer-valued expression (not restricted the way `&`'s operand is -
    // `**pp = 5;` needs `target` to itself be `*pp`, a TermDeref, not a bare
    // ident). A separately hard-coded statement shape, mirroring StmtAssign's
    // existing convention of special-casing each assignable form rather than
    // introducing a general lvalue-expression system.
    struct StmtDerefAssign {
        Expr* target;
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

    struct StmtStruct {
        Token ident;
        std::vector<StmtLet*> fields;
    };

    struct Stmt {
        std::variant<StmtExit*, StmtLet*, StmtAssign*, Scope*, StmtIf*, StmtReturn*, StmtCall*, StmtDerefAssign*> varStmt;
    };
    struct Program {
        std::vector<Stmt*> stmts;
        std::vector<Function*> functions;
    };

    struct Param {
        Token ident;
        Type* type;
    };

    struct Function {
        Token ident;
        std::vector<Param> params;
        Type* returnType;
        Scope* scope;
    };

}

class Parser {
public:
    inline explicit Parser(const std::vector<Token>& tokens)
        : _tokens(std::move(tokens)), _alloc(1024 * 1024 * 4) {
    }

    node::Type* parseType() {
        auto typeNode = _alloc.alloc<node::Type>();
        if (auto typeToken = tryConsumeToken(TokenType::t_typeName)) {
            if (typeToken.value().value.has_value()) {
                std::string typeName = typeToken.value().value.value();
                if (typeName == "int") {
                    typeNode->kind = node::TypeKind::Int;
                }
                else if (typeName == "int64") {
                    typeNode->kind = node::TypeKind::Int_64;
                }
                else if (typeName == "int32") {
                    typeNode->kind = node::TypeKind::Int_32;
                }
                else if (typeName == "int16") {
                    typeNode->kind = node::TypeKind::Int_16;
                }
                else if (typeName == "int8") {
                    typeNode->kind = node::TypeKind::Int_8;
                }
                else if (typeName == "char") {
                    typeNode->kind = node::TypeKind::Char;
                }
                else if (typeName == "bool") {
                    typeNode->kind = node::TypeKind::Bool;
                }
                else {
                    std::cerr << "Unknown type name: " << typeName << " on line: " << typeToken.value().lineNum << " in file " << typeToken.value().fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
        }
        // else if (auto customTypeToken = tryConsumeToken(TokenType::t_ident)) {
        //     typeNode->kind = node::TypeKind::Custom;
        //     typeNode->ident = qualifyCurrentNamespaceIdentifier(customTypeToken.value());
        // }

        // Postfix '*' - wraps the type once per trailing '*', so `int8**`
        // becomes Pointer{pointee: Pointer{pointee: Int_8}}. Shared by every
        // parseType() call site (let/param/return annotations) for free.
        while (tryConsumeToken(TokenType::t_mult)) {
            auto ptrType = _alloc.alloc<node::Type>();
            ptrType->kind = node::TypeKind::Pointer;
            ptrType->pointee = typeNode;
            typeNode = ptrType;
        }
        return typeNode;
    }

    std::vector<node::Param> parseParamList(){
       //loop ident : type separated by a t_comma until )
        std::vector<node::Param> params;
        while (peekToken().has_value() && peekToken().value().type != TokenType::t_closeParen) {
            std::optional<Token> isConst = tryConsumeToken(TokenType::t_globalConst);
            Token ident = tryConsumeToken(TokenType::t_ident, "Expected identifier in parameter list").value();
            if (isConst.has_value() && isConst.value().isGlobal == false && isConst.value().isConst == true) {
                ident.isConst = true;
            }
            if (isConst.has_value() && isConst.value().isGlobal == true) {
                std::cerr << "Global parameters are not allowed to be declared in parameter list on line: " << isConst.value().lineNum << " in file " << isConst.value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_colon, "Expected ':' after identifier in parameter list");
            node::Type* type = parseType();

            params.push_back({qualifyCurrentNamespaceIdentifier(ident), type});
            if (peekToken().has_value() && peekToken().value().type == TokenType::t_comma) {
                consumeToken(); // consume the comma
            }
            else if (peekToken().has_value() && peekToken().value().type == TokenType::t_closeParen) {
                break; // end of parameter list
            }
            else {
                std::cerr << "Expected ',' or ')' in parameter list on line: " << peekToken().value().lineNum << " in file " << peekToken().value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }
        tryConsumeToken(TokenType::t_closeParen, "Expected ')' after parameter list");
        return params;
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
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident && peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_namespaceExplr) {
            Token lhs = consumeToken();
            node::Namespace* ns = parseNamespace(lhs);
            if (tryConsumeToken(TokenType::t_openParen)) {
                // ns::sub::func(args) — a namespaced call, not a namespaced variable read.
                auto termCall = _alloc.alloc<node::TermCall>();
                Token callIdent = lhs;
                callIdent.value = resolveNamespace(ns, lhs._namespace);
                termCall->ident = callIdent;
                termCall->args = parseArgList();
                auto term = _alloc.alloc<node::Term>();
                term->varTerm = termCall;
                return term;
            }
            auto termNamespace = _alloc.alloc<node::TermNamespace>();
            termNamespace->ns = ns;
            auto expr = _alloc.alloc<node::Term>();
            expr->varTerm = termNamespace;
            return expr;
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident && peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_openParen) {
            // Direct call: ident(args) — checked before the plain-ident branch below,
            // otherwise that branch would always consume the ident first and this
            // would never be reached.
            Token callIdent = consumeToken();
            consumeToken(); // '('
            auto termCall = _alloc.alloc<node::TermCall>();
            termCall->ident = qualifyCurrentNamespaceIdentifier(callIdent);
            termCall->args = parseArgList();
            auto term = _alloc.alloc<node::Term>();
            term->varTerm = termCall;
            return term;
        }
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_ident) {//Is token an identifier
            auto nodeTermIdent = _alloc.alloc<node::TermIdent>();
            nodeTermIdent->ident = qualifyCurrentNamespaceIdentifier(consumeToken());
            auto expr = _alloc.alloc<node::Term>();
            expr->varTerm = nodeTermIdent;
            return expr;
        }
        // Cast term: '(' Type ')' Expr — e.g. `(int64) x + y` casts the whole
        // trailing expression, not just the next term (parseExpr(), not parseTerm()).
        // Only taken when a type name immediately follows the '(', so it never
        // shadows the generic parenthesized-expression branch below (an expression
        // can't start with a reserved type-name token).
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_openParen &&
                 peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_typeName) {
            consumeToken(); // '('
            auto termCast = _alloc.alloc<node::TermCast>();
            termCast->targetType = parseType();
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after type in cast expression");
            if (auto operand = parseExpr()) {
                termCast->expr = operand.value();
            }
            else {
                std::cerr << "Expected an expression after cast on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            auto term = _alloc.alloc<node::Term>();
            term->varTerm = termCast;
            return term;
        }
        // Functional-style cast term: Type '(' Expr ')' — e.g. `int64(a + b)`, the
        // call-like conversion syntax used in std.h. Unambiguous as its own branch:
        // a call starts with t_ident, this starts with the reserved t_typeName
        // token, so the two can never be confused.
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_typeName &&
                 peekToken(1).has_value() && peekToken(1).value().type == TokenType::t_openParen) {
            auto termCast = _alloc.alloc<node::TermCast>();
            termCast->targetType = parseType();
            tryConsumeToken(TokenType::t_openParen, "Expected '(' after type in cast expression");
            if (auto operand = parseExpr()) {
                termCast->expr = operand.value();
            }
            else {
                std::cerr << "Expected an expression after cast on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_closeParen, "Expected ')' after cast expression");
            auto term = _alloc.alloc<node::Term>();
            term->varTerm = termCast;
            return term;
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
        else if (auto charLit = tryConsumeToken(TokenType::t_char_lit)) {
            auto nodeCharLit = _alloc.alloc<node::TermCharLit>();
            nodeCharLit->char_lit = charLit.value();
            auto term = _alloc.alloc<node::Term>();
            term->varTerm = nodeCharLit;
            return term;
        }
        else if (auto boolLit = tryConsumeToken(TokenType::t_bool_lit)) {
            auto nodeBoolLit = _alloc.alloc<node::TermBoolLit>();
            nodeBoolLit->bool_lit = boolLit.value();
            auto term = _alloc.alloc<node::Term>();
            term->varTerm = nodeBoolLit;
            return term;
        }
        else if (auto negate = tryConsumeToken(TokenType::t_minus)) {
            if (auto operand = parseTerm()) {
                auto termNegate = _alloc.alloc<node::TermNegate>();
                auto term = _alloc.alloc<node::Term>();
                term->varTerm = termNegate;
                termNegate->term = operand.value();
                return term;
            }
        }
        // Address-of: '&' Term — e.g. `&x`. Same unary-prefix shape as '-'
        // above: recurses on parseTerm() (not parseExpr()), so it binds to
        // only the next single term. Whether the operand is actually a bare
        // variable (not an arbitrary expression) is a type-checking concern,
        // not a parsing one — see TermAddressOf's checkTerm arm.
        else if (auto amp = tryConsumeToken(TokenType::t_amp)) {
            if (auto operand = parseTerm()) {
                auto termAddr = _alloc.alloc<node::TermAddressOf>();
                termAddr->term = operand.value();
                auto term = _alloc.alloc<node::Term>();
                term->varTerm = termAddr;
                return term;
            }
            std::cerr << "Expected a variable after '&' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
            exit(EXIT_FAILURE);
        }
        // Dereference-as-read: '*' Term — e.g. `*p`. No ambiguity with binary
        // '*' (multiplication): parseTerm() is only ever called in prefix
        // position (start of an expression, or right after another prefix
        // operator) - the infix/binary '*' is only ever recognized inside
        // parseExpr()'s precedence-climbing loop, which runs after a term
        // already exists on the left. Same reasoning that already
        // disambiguates unary vs. binary '-'.
        else if (auto star = tryConsumeToken(TokenType::t_mult)) {
            if (auto operand = parseTerm()) {
                auto termDeref = _alloc.alloc<node::TermDeref>();
                termDeref->term = operand.value();
                auto term = _alloc.alloc<node::Term>();
                term->varTerm = termDeref;
                return term;
            }
            std::cerr << "Expected an expression after '*' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
            exit(EXIT_FAILURE);
        }
        return {};
    }

    // Assumes the opening '(' has already been consumed; consumes the closing ')'.
    std::vector<node::Expr*> parseArgList() {
        std::vector<node::Expr*> args;
        while (peekToken().has_value() && peekToken()->type != TokenType::t_closeParen) {
            if (auto argExpr = parseExpr()) {
                args.push_back(argExpr.value());
            }
            else {
                std::cerr << "Invalid argument expression in function call on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            if (peekToken().has_value() && peekToken()->type == TokenType::t_comma) {
                consumeToken(); // consume the comma
            }
            else {
                break;
            }
        }
        tryConsumeToken(TokenType::t_closeParen, "Expected ')' after function call arguments");
        return args;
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
            else if (op.type == TokenType::t_equiv) {
                auto equiv = _alloc.alloc<node::BinaryExprEquiv>();
                exprLhs2->varExpr = exprLhs->varExpr;
                equiv->lhs = exprLhs2;
                equiv->rhs = exprRhs.value();
                expr->varBinaryExpr = equiv;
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
        //Let Statement:  let (const | global)? ident (: Type)? = Expr ;
        else if (tryConsumeToken(TokenType::t_let)) {
            if (auto gcToken = tryConsumeToken(TokenType::t_globalConst)) {
                auto gcToken2 = tryConsumeToken(TokenType::t_globalConst);
                if (auto ident = tryConsumeToken(TokenType::t_ident)) {
                    if (tryConsumeToken(TokenType::t_colon)) {
                        auto stmtLet = _alloc.alloc<node::StmtLet>();
                        stmtLet->ident = qualifyCurrentNamespaceIdentifier(ident.value());
                        if (gcToken->isGlobal || (gcToken2.has_value() && gcToken2->isGlobal)) {
                            stmtLet->ident.isGlobal = true;
                        }
                        if (gcToken->isConst || (gcToken2.has_value() && gcToken2->isConst)) {
                            stmtLet->ident.isConst = true;
                        }
                        stmtLet->annotatedType = parseType();
                        tryConsumeToken(TokenType::t_equal, "Expected '=' after let declaration");
                        if (auto nodeExpr = parseExpr()) {
                            stmtLet->expr = nodeExpr.value();
                        }
                        else {
                            std::cerr << "Invalid expression on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                            exit(EXIT_FAILURE);
                        }
                        tryConsumeToken(TokenType::t_semi, "Expected ';' after expression");
                        auto stmt = _alloc.alloc<node::Stmt>();
                        stmt->varStmt = stmtLet;
                        return stmt;
                    }
                    else {
                        auto stmtLet = _alloc.alloc<node::StmtLet>();
                        stmtLet->ident = qualifyCurrentNamespaceIdentifier(ident.value());
                        if (gcToken->isGlobal || (gcToken2.has_value() && gcToken2->isGlobal)) {
                            stmtLet->ident.isGlobal = true;
                        }
                        if (gcToken->isConst || (gcToken2.has_value() && gcToken2->isConst)) {
                           stmtLet->ident.isConst = true;
                        }
                        tryConsumeToken(TokenType::t_equal, "Expected '=' after let declaration");
                        if (auto nodeExpr = parseExpr()) {
                            stmtLet->expr = nodeExpr.value();
                        }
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
                else {
                    std::cerr << "Expected identifier after 'let (const / global)' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
            else if (auto ident = tryConsumeToken(TokenType::t_ident)) {
                if (tryConsumeToken(TokenType::t_colon)) {
                    auto stmtLet = _alloc.alloc<node::StmtLet>();
                    stmtLet->ident = qualifyCurrentNamespaceIdentifier(ident.value());
                    stmtLet->annotatedType = parseType();
                    tryConsumeToken(TokenType::t_equal, "Expected '=' after let declaration");
                    if (auto nodeExpr = parseExpr()) {
                        stmtLet->expr = nodeExpr.value();
                    }
                    else {
                        std::cerr << "Invalid expression on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                        exit(EXIT_FAILURE);
                    }
                    tryConsumeToken(TokenType::t_semi, "Expected ';' after expression");
                    auto stmt = _alloc.alloc<node::Stmt>();
                    stmt->varStmt = stmtLet;
                    return stmt;
                }
                else {
                    auto stmtLet = _alloc.alloc<node::StmtLet>();
                    stmtLet->ident = qualifyCurrentNamespaceIdentifier(ident.value());
                    tryConsumeToken(TokenType::t_equal, "Expected '=' after let declaration");
                    if (auto nodeExpr = parseExpr()) {
                        stmtLet->expr = nodeExpr.value();
                    }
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
            else {
                std::cerr << "Expected identifier after 'let' on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
        }
        //Return statement: return Expr? ;
        else if (peekToken().has_value() && peekToken().value().type == TokenType::t_return) {
            consumeToken(); // consume 'return'
            auto stmtReturn = _alloc.alloc<node::StmtReturn>();
            if (!tryConsumeToken(TokenType::t_semi)) {
                if (auto expr = parseExpr()) {
                    stmtReturn->expr = expr.value();
                }
                else {
                    std::cerr << "Invalid expression in 'return' statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
                tryConsumeToken(TokenType::t_semi, "Expected ';' after return statement");
            }
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtReturn;
            return stmt;
        }
        //Call as a bare statement: ident(args); — namespaced idents (ns::ident) are
        //handled separately below, since '::' alone doesn't tell us yet whether a
        //call or an assignment follows.
        else if (peekToken().has_value() && peekToken()->type == TokenType::t_ident &&
                 peekToken(1).has_value() && peekToken(1)->type == TokenType::t_openParen) {
            auto expr = parseExpr();
            node::TermCall* call = nullptr;
            if (expr.has_value()) {
                if (auto* termPtr = std::get_if<node::Term*>(&expr.value()->varExpr)) {
                    if (auto* callPtr = std::get_if<node::TermCall*>(&(*termPtr)->varTerm)) {
                        call = *callPtr;
                    }
                }
            }
            if (!call) {
                std::cerr << "Expected a function call statement on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_semi, "Expected ';' after call statement");
            auto stmtCall = _alloc.alloc<node::StmtCall>();
            stmtCall->term = call;
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtCall;
            return stmt;
        }
        // Namespaced statement: ns::sub::ident(args); (a call) or ns::sub::ident = Expr;
        // (an assignment). The '::' path is parsed once here and then dispatched on
        // whichever token follows it — previously this whole shape was assumed to always
        // be a call, so `ns::ident = expr;` would parse the namespace path as a plain
        // namespaced *read* (TermNamespace, not TermCall) and then fail with "Expected a
        // function call statement" before ever reaching namespace/identifier validation.
        else if (peekToken().has_value() && peekToken()->type == TokenType::t_ident &&
                 peekToken(1).has_value() && peekToken(1)->type == TokenType::t_namespaceExplr) {
            Token lhs = consumeToken();
            node::Namespace* ns = parseNamespace(lhs);
            if (tryConsumeToken(TokenType::t_openParen)) {
                auto termCall = _alloc.alloc<node::TermCall>();
                Token callIdent = lhs;
                callIdent.value = resolveNamespace(ns, lhs._namespace);
                termCall->ident = callIdent;
                termCall->args = parseArgList();
                tryConsumeToken(TokenType::t_semi, "Expected ';' after call statement");
                auto stmtCall = _alloc.alloc<node::StmtCall>();
                stmtCall->term = termCall;
                auto stmt = _alloc.alloc<node::Stmt>();
                stmt->varStmt = stmtCall;
                return stmt;
            }
            if (tryConsumeToken(TokenType::t_equal)) {
                auto stmtAssign = _alloc.alloc<node::StmtAssign>();
                Token assignIdent = lhs;
                assignIdent.value = resolveNamespace(ns, lhs._namespace);
                stmtAssign->ident = assignIdent;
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
            std::cerr << "Expected '(' or '=' after namespaced identifier on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
            exit(EXIT_FAILURE);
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
        // Pointer-write statement: '*' Expr '=' Expr ';' — e.g. `*p = 5;`.
        // The leading '*' is consumed here by the statement itself, not
        // wrapped into a TermDeref — the remaining tokens are handed to the
        // ordinary parseExpr(), so `**pp = 5;` naturally parses `target` as
        // `*pp` (a TermDeref wrapping TermIdent{pp}), via parseTerm()'s own
        // '*'-prefix branch, with no special multi-level-deref case needed.
        // No ambiguity with any other branch here: nothing else in
        // parseStmt() keys off a leading t_mult, and this grammar has no
        // generic bare-expression-statement form at all.
        else if (peekToken().has_value() && peekToken()->type == TokenType::t_mult) {
            consumeToken(); // leading '*'
            auto stmtDerefAssign = _alloc.alloc<node::StmtDerefAssign>();
            if (auto targetExpr = parseExpr()) {
                stmtDerefAssign->target = targetExpr.value();
            }
            else {
                std::cerr << "Invalid pointer expression in dereference-assignment on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_equal, "Expected '=' after dereference-assignment target");
            if (auto rhsExpr = parseExpr()) {
                stmtDerefAssign->expr = rhsExpr.value();
            }
            else {
                std::cerr << "Invalid expression in dereference-assignment on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            tryConsumeToken(TokenType::t_semi, "Expected ';' after dereference-assignment");
            auto stmt = _alloc.alloc<node::Stmt>();
            stmt->varStmt = stmtDerefAssign;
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

    node::Function* parseFunction() {
        consumeToken(); //Consume func token
        if (auto ident = tryConsumeToken(TokenType::t_ident, "Expected identifier after 'func'")) {
            if (tryConsumeToken(TokenType::t_openParen, "Expected '(' after function identifier")) {
                auto funcNode = _alloc.alloc<node::Function>();
                funcNode->ident = qualifyCurrentNamespaceIdentifier(ident.value());
                funcNode->params = parseParamList(); //This consumes ')' token if it exists, otherwise it will throw an error
                if (auto type = tryConsumeToken(TokenType::t_colon)) {
                    funcNode->returnType = parseType();
                }
                else {
                    auto voidType = _alloc.alloc<node::Type>();
                    voidType->kind = node::TypeKind::Void;
                    funcNode->returnType = voidType;
                }
                if (auto scope = parseScope()) {
                    funcNode->scope = scope.value();
                }
                else {
                    std::cerr << "Expected '{' to begin function body on line: " << peekToken(-1).value().lineNum << " in file " << peekToken(-1).value().fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
                return funcNode;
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
            else if (peekToken().has_value() && peekToken()->type == TokenType::t_func) {
                if (auto func = parseFunction()) {
                    program.functions.push_back(func);
                }
                else {
                    std::cerr << "Invalid function definition on line: " << peekToken().value().lineNum << " in file: " << peekToken().value().fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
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

    // Mirrors CodeGen::resolveNamespace / typeCheck::resolveNamespace so all three
    // stages agree byte-for-byte on how a `ns::sub::name` path is flattened.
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

    static std::string typeKindToString(const node::TypeKind* kind) {
        switch (*kind) {
            case node::TypeKind::Int:
                return "int";
            case node::TypeKind::Int_64:
                return "int64";
            case node::TypeKind::Int_32:
                return "int32";
            case node::TypeKind::Int_16:
                return "int16";
            case node::TypeKind::Int_8:
                return "int8";
            case node::TypeKind::Char:
                return "char";
            case node::TypeKind::Bool:
                return "bool";
            case node::TypeKind::Void:
                return "void";
            case node::TypeKind::Pointer:
                return "pointer";
            case node::TypeKind::Unresolved:
            default:
                return "<unresolved>";
        }
    }

    // Strict superset of typeKindToString: renders a fully-resolved Type,
    // recursing through a pointer's pointee to produce e.g. "int8*"/"int8**"
    // (postfix, matching the surface syntax written in source) instead of
    // the bare "pointer" fallback typeKindToString must use when only an
    // enum value - no pointee - is in hand. Falls back to typeKindToString
    // for every non-pointer kind.
    static std::string typeToString(const node::Type& type) {
        if (type.kind == node::TypeKind::Pointer) {
            return typeToString(*type.pointee) + "*";
        }
        return typeKindToString(&type.kind);
    }

    std::vector<Token> _tokens;
    size_t _cIndex = 0;
    ArenaAlloc _alloc;
};

#endif //OXYGEN_PARSER_HPP
