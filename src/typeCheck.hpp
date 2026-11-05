//
// Created by tfdel on 04/09/2026.
//

#ifndef OXYGEN_TYPECHECK_HPP
#define OXYGEN_TYPECHECK_HPP

#include <algorithm>
#include <stdexcept>

#include "parser.hpp"
#include "ident.hpp"

class typeCheck {
public:
    inline explicit typeCheck(node::Program prog)
        : _prog(std::move(prog)) {}

    struct Symbol {
        std::string name;
        std::string _namespace;
        node::Type type;
    };

    struct CustomType {
        std::string name;
        std::string _namespace;
    };

    struct FunctionSignature {
        std::string name, _namespace;
        std::vector<node::Type> paramTypes;
        // Full Type, not just a bare TypeKind - otherwise a function
        // returning int8* and one returning int32* would be
        // indistinguishable to any caller-side check (both would just read
        // as "Pointer").
        node::Type returnType;
    };

    void checkTerm(node::Term* term) {
        struct termVisitor {
            typeCheck* tc;
            node::Term* term;
            void operator()(const node::TermIntLit* i)  const { term->type = {node::TypeKind::Int};  }
            void operator()(const node::TermCharLit* c) const { term->type = {node::TypeKind::Char}; }
            void operator()(const node::TermBoolLit* b) const { term->type = {node::TypeKind::Bool}; }
            void operator()(const node::TermParen* p) const {
                tc->checkExpr(p->expr);
                term->type = p->expr->type;      // paren type = inner expr type
            }
            void operator()(const node::TermIdent* id) const {
                if (!id->ident.value.has_value()) {
                    std::cerr << "Identifier is missing value\n";
                    exit(EXIT_FAILURE);
                }
                const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                    id->ident.value.value(),
                    id->ident._namespace
                );
                tc->requireDeclared(resolved, id->ident);
                term->type = tc->lookupSymbol(resolved.ns, resolved.name).value();
            }
            void operator()(const node::TermNamespace* ns) const {
                const std::string namespaceStr = typeCheck::resolveNamespace(ns->ns, ns->ns->lhs._namespace);
                const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                    namespaceStr,
                    ns->ns->lhs._namespace
                );
                tc->requireDeclared(resolved, ns->ns->lhs);
                term->type = tc->lookupSymbol(resolved.ns, resolved.name).value();
            }

            void operator()(const node::TermNegate* neg) const {
                tc->checkTerm(neg->term);
                // Any signed integer width may be negated (int8, int16, int32, int64/int) -
                // not just the default `int`, now that narrower widths exist.
                if (!node::isIntegerKind(neg->term->type.kind)) {
                    std::cerr << "Negation operator '-' requires int operand, got '"
                              << typeKindToString(neg->term->type.kind) << "'\n";
                    exit(EXIT_FAILURE);
                }
                // Negation must preserve the operand's own width (negating an int8 stays an
                // int8, etc.) rather than collapsing every width to the default `int`, since
                // that width is what any later coercion/range-check sees for this term.
                term->type = {.kind = neg->term->type.kind};
            }

            // A call used as an expression term (e.g. `exit(add(1,2));`). Looks up the
            // callee's pre-registered signature (see registerFunctionSignatures - this is
            // what makes forward references and recursion work regardless of textual
            // order), validates the argument list against it, and the term's type becomes
            // the function's declared return type - which may be `void`; callers that
            // can't accept `void` (arithmetic, `let` without annotation, `exit`, `if`, ...)
            // reject it themselves via their own `!= Int`/`!= Bool` checks.
            void operator()(const node::TermCall* call) const {
                const FunctionSignature& sig = tc->requireValidCall(call);
                term->type = sig.returnType;
            }

            // `(Type) Expr` / `Type(Expr)` as an expression - both sides must be some
            // integer width; the term's resolved type becomes the cast's target width.
            void operator()(const node::TermCast* cast) const {
                tc->checkExpr(cast->expr);
                if (!node::isIntegerKind(cast->targetType->kind)) {
                    std::cerr << "Cast target type must be an integer width, got '"
                              << typeKindToString(cast->targetType->kind) << "'\n";
                    exit(EXIT_FAILURE);
                }
                if (!node::isIntegerKind(cast->expr->type.kind)) {
                    std::cerr << "Cast source expression must be an integer width, got '"
                              << typeKindToString(cast->expr->type.kind) << "'\n";
                    exit(EXIT_FAILURE);
                }
                term->type = node::Type{.kind = cast->targetType->kind};
            }

            // '&' (address-of) - restricted to a bare variable read (exactly
            // a TermIdent or TermNamespace, checked structurally before doing
            // anything else) - not an arbitrary expression, and deliberately
            // not even a parenthesized variable (&(x) is rejected; write &x).
            // No unwrapping logic anywhere: this is the entirety of the
            // "lvalue restriction" for this operator.
            void operator()(const node::TermAddressOf* addr) const {
                if (!std::get_if<node::TermIdent*>(&addr->term->varTerm) &&
                    !std::get_if<node::TermNamespace*>(&addr->term->varTerm)) {
                    std::cerr << "'&' (address-of) may only be applied to a plain variable\n";
                    exit(EXIT_FAILURE);
                }
                tc->checkTerm(addr->term);
                term->type.kind = node::TypeKind::Pointer;
                // Points at the operand's own already-resolved .type field,
                // not a freshly-allocated Type - stable because addr->term
                // is itself arena-allocated and outlives type-checking (see
                // plan.md §13.2's arena note - same pattern StmtLet already
                // uses for resolvedType).
                term->type.pointee = &addr->term->type;
            }

            // '*' (dereference-as-read) - the operand must already be
            // Pointer-typed; the term's resolved type becomes the pointee's
            // type (a by-value copy, so the pointee chain stays intact for
            // chained derefs like **pp).
            void operator()(const node::TermDeref* deref) const {
                tc->checkTerm(deref->term);
                if (deref->term->type.kind != node::TypeKind::Pointer) {
                    std::cerr << "Dereference operator '*' requires a pointer operand, got '"
                              << typeKindToString(deref->term->type.kind) << "'\n";
                    exit(EXIT_FAILURE);
                }
                term->type = *deref->term->type.pointee;
            }

        };
        std::visit(termVisitor{this, term}, term->varTerm);    }

    void checkExpr(node::Expr* expr) {
        struct exprVisitor {
            typeCheck* tc;
            node::Expr* expr;
            void operator()(node::Term* term) const {
                tc->checkTerm(term);
                expr->type = term->type;
            }
            void operator()(node::BinaryExpr* binExpr) const {
                expr->type = tc->checkBinaryExpr(binExpr);
            }
        };
        std::visit(exprVisitor{this, expr}, expr->varExpr);
    }

    // Arithmetic binary ops: both operands must be `int` (v1); result is `int`.
    node::Type checkBinaryExpr(node::BinaryExpr* binExpr) {
        struct binVisitor {
            typeCheck* tc;
            node::Type operator()(const node::BinaryExprAdd* e) const { return tc->checkArithmeticOperands(e->lhs, e->rhs, "+"); }
            node::Type operator()(const node::BinaryExprSub* e) const { return tc->checkArithmeticOperands(e->lhs, e->rhs, "-"); }
            node::Type operator()(const node::BinaryExprMul* e) const { return tc->checkArithmeticOperands(e->lhs, e->rhs, "*"); }
            node::Type operator()(const node::BinaryExprDiv* e) const { return tc->checkArithmeticOperands(e->lhs, e->rhs, "/"); }
            node::Type operator()(const node::BinaryExprEquiv* e) const { return tc->checkComparisonOperands(e->lhs, e->rhs, "=="); }
        };
        return std::visit(binVisitor{this}, binExpr->varBinaryExpr);
    }

    void checkStmt(node::Stmt* stmt) {
        struct stmtVisitor {
            typeCheck* tc;
            void operator()(const node::StmtLet* let) const {
                tc->checkExpr(let->expr);
                // Before declaring a real mismatch, give a bare (possibly negated) integer
                // literal a chance to narrow/widen to the annotated width - e.g.
                // `let a : int8 = 5;` or `let a : int8 = -100;`. coerceIntegerExprTo mutates
                // let->expr->type in place on success, so the `!=` check below then sees
                // them as equal and no error is raised; a non-literal expression of a
                // mismatched width is untouched and still falls through to the error.
                if (let->annotatedType.has_value()
                    && !(let->expr->type == *let->annotatedType.value())
                    && !tc->coerceIntegerExprTo(let->expr, let->annotatedType.value()->kind)) {
                    std::cerr << "Type mismatch in let statement: annotated type '"
                              << typeToString(*let->annotatedType.value())
                              << "' does not match expression type '"
                              << typeToString(let->expr->type) << "'\n";
                    exit(EXIT_FAILURE);
                }
                else if (let->expr->type.kind == node::TypeKind::Unresolved && !let->annotatedType.has_value()) {
                    std::cerr << "Cannot infer type for let statement without annotation\n";
                    exit(EXIT_FAILURE);
                }
                // A void call (e.g. `let x = doThing();`) has no value to store. This is
                // only reachable with no annotation - `let x: int = voidFn();` is already
                // rejected above by the ordinary annotation-mismatch check, since Void != Int.
                else if (let->expr->type.kind == node::TypeKind::Void && !let->annotatedType.has_value()) {
                    std::cerr << "Cannot initialize a variable with a void expression on line: "
                              << let->ident.lineNum << " in file " << let->ident.fileName << "\n";
                    exit(EXIT_FAILURE);
                }
                else {
                    let->resolvedType = let->annotatedType.value_or(&let->expr->type);

                    if (!let->ident.value.has_value()) {
                        std::cerr << "Identifier is missing value\n";
                        exit(EXIT_FAILURE);
                    }
                    // ident.value arrives already namespace-qualified (see
                    // Parser::qualifyCurrentNamespaceIdentifier) - decode it back into
                    // the bare name + namespace, matching the keys checkTerm looks up.
                    const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                        let->ident.value.value(),
                        let->ident._namespace
                    );

                    if (tc->lookupSymbol(resolved.ns, resolved.name).has_value()) {
                        std::cerr << "Identifier: " << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                                  << " is already declared on line: " << let->ident.lineNum
                                  << " in file " << let->ident.fileName << "\n";
                        exit(EXIT_FAILURE);
                    }
                    // global+const must be checked before either flag alone - otherwise
                    // the plain isVarConst() branch below would always win and a `let
                    // global const` declaration could never reach _globalConsts.
                    if (isVarConst(let->ident) && isVarGlobal(let->ident)) {
                        tc->_globalConsts.push_back({resolved.name, ident::GLOBAL_NAMESPACE, *let->resolvedType});
                    }
                    else if (isVarGlobal(let->ident)) {
                        tc->_globals.push_back({resolved.name, ident::GLOBAL_NAMESPACE, *let->resolvedType});
                    }
                    else if (isVarConst(let->ident)) {
                        tc->_consts.push_back({resolved.name, resolved.ns, *let->resolvedType});
                    }
                    else {
                        tc->_symbols.push_back({resolved.name, resolved.ns, *let->resolvedType});
                    }
                }
            }
            void operator()(const node::StmtExit* exitStmt) const {
                tc->checkExpr(exitStmt->expr);
                // Any integer width is acceptable to `exit(...)` now, not just the default
                // `int` - the OS only ever observes the low 8 bits of whatever value ends up
                // in rax regardless of its declared width.
                if (!node::isIntegerKind(exitStmt->expr->type.kind)) {
                    std::cerr << "Exit statement requires int expression, got '"
                              << typeKindToString(exitStmt->expr->type.kind) << "'\n";
                    exit(EXIT_FAILURE);
                }

            }
            void operator()(const node::StmtAssign* assign) const {

                tc->checkExpr(assign->expr);
                const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                    assign->ident.value.value(),
                    assign->ident._namespace
                );
                //Check var defined, check type matches
                tc->requireDeclared(resolved, assign->ident); //Check var defined
                // Keep the full Type (not just .kind) - a bare-kind comparison below
                // would consider every pointer type equal regardless of pointee
                // (int8* and int32* would both just read as "Pointer").
                // _globalConsts entries all carry ns == GLOBAL_NAMESPACE (see StmtLet
                // above), so this second lookup is a name-only match, matching how a
                // global const is visible/assignable from anywhere.
                std::optional<Symbol> sym = tc->lookupSymbolIn(tc->_consts, resolved.ns, resolved.name);
                std::optional<Symbol> globalConstSym = tc->lookupSymbolIn(tc->_globalConsts, ident::GLOBAL_NAMESPACE, resolved.name);
                if (sym.has_value() || globalConstSym.has_value()) {
                    std::cerr << "Cannot reassign a const variable '"
                              << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                              << "'\n";
                    exit(EXIT_FAILURE);
                }
                const node::Type lhsType = tc->lookupSymbol(resolved.ns, resolved.name).value();
                

                // Give a bare (possibly negated) integer literal on the right-hand side a
                // chance to adopt the variable's exact width (e.g. `a = 5;` where `a` is an
                // `int8`) before comparing - this mutates assign->expr->type in place on
                // success, so it's read fresh afterwards to pick up that change.
                tc->coerceIntegerExprTo(assign->expr, lhsType.kind);
                if (!(assign->expr->type == lhsType)) { //Check type matches
                    std::cerr << "Type mismatch in assignment: variable '"
                              << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                              << "' has type '" << typeToString(lhsType)
                              << "' but expression has type '" << typeToString(assign->expr->type) << "'\n";
                    exit(EXIT_FAILURE);
                }
            }
            // '*target = expr;' - writes through a pointer. target must be
            // Pointer-typed; expr is checked against the pointee's type
            // (with the same bare-literal narrowing chance every other
            // assignment-like check in this file gives the RHS).
            void operator()(const node::StmtDerefAssign* derefAssign) const {
                tc->checkExpr(derefAssign->target);
                if (derefAssign->target->type.kind != node::TypeKind::Pointer) {
                    std::cerr << "Cannot dereference a non-pointer expression of type '"
                              << typeKindToString(derefAssign->target->type.kind)
                              << "' for assignment\n";
                    exit(EXIT_FAILURE);
                }
                tc->checkExpr(derefAssign->expr);
                const node::Type pointeeType = *derefAssign->target->type.pointee;
                tc->coerceIntegerExprTo(derefAssign->expr, pointeeType.kind);
                if (!(derefAssign->expr->type == pointeeType)) {
                    std::cerr << "Type mismatch in pointer write: dereferenced target has pointee type '"
                              << typeToString(pointeeType) << "' but right-hand side has type '"
                              << typeToString(derefAssign->expr->type) << "'\n";
                    exit(EXIT_FAILURE);
                }
            }
            void operator()(const node::Scope* scope) const {
                tc->beginScope();
                for (const auto& stmt : scope->stmts) {
                    tc->checkStmt(stmt);
                }
                tc->endScope();
            }
            void operator()(const node::StmtIf* ifStmt) const {
                tc->checkExpr(ifStmt->expr);

                if (!tc->isConditionType(ifStmt->expr->type.kind)) {
                    std::cerr << "If statement requires bool expression, got '"
                              << typeKindToString(ifStmt->expr->type.kind) << "'\n";
                    exit(EXIT_FAILURE);
                }
                struct ifPredVisitor {
                    typeCheck* tc;
                    void operator()(const node::IfPredElIf* elif) const {
                        tc->checkExpr(elif->expr);
                        if (!tc->isConditionType(elif->expr->type.kind)) {
                            std::cerr << "Elif statement requires bool expression, got '"
                                      << typeKindToString(elif->expr->type.kind) << "'\n";
                            exit(EXIT_FAILURE);
                        }
                        for (const auto& stmt : elif->scope->stmts) {
                            tc->checkStmt(stmt);
                        }
                        if (elif->_IfPred.has_value()) {
                            std::visit(*this, elif->_IfPred.value()->varIfPred);
                        }
                    }

                    void operator()(const node::IfPredElse* else_) const {
                        for (const auto& stmt : else_->scope->stmts) {
                            tc->checkStmt(stmt);
                        }
                    }
                };

                if (ifStmt->_IfPred.has_value()) {
                    ifPredVisitor visitor{tc};
                    std::visit(visitor, ifStmt->_IfPred.value()->varIfPred);
                }
            }
            // `return expr?;` - only legal inside a function body (checkFunction sets
            // _inFunction/_currentFunctionReturnType for the duration of that body, and
            // restores the enclosing state - top-level or an outer function, though v1 has
            // no nested functions - once it's done). A void function must return nothing;
            // a non-void function must return exactly its declared type.
            void operator()(const node::StmtReturn* ret) const {
                if (!tc->_inFunction) {
                    std::cerr << "'return' used outside of a function\n";
                    exit(EXIT_FAILURE);
                }
                const node::Type expected = tc->_currentFunctionReturnType.value();
                if (ret->expr.has_value()) {
                    tc->checkExpr(ret->expr.value());
                    // Let a bare (possibly negated) integer literal narrow/widen to the
                    // function's declared return width before comparing (e.g.
                    // `return 5;` from a function declared to return `int8`). Harmless
                    // no-op when `expected` is Void/Bool/Char/etc. - coerceIntegerExprTo's
                    // own integer-kind guard rejects those targets without mutating anything.
                    tc->coerceIntegerExprTo(ret->expr.value(), expected.kind);
                    const node::Type& got = ret->expr.value()->type;
                    if (expected.kind == node::TypeKind::Void) {
                        std::cerr << "Cannot return a value of type '" << typeToString(got)
                                  << "' from a void function\n";
                        exit(EXIT_FAILURE);
                    }
                    // Full-Type comparison (not just .kind) - this is what actually
                    // catches a function declared to return int32* whose `return`
                    // expression is int8*; a bare-kind comparison would see both as
                    // just "Pointer" and wrongly accept it.
                    if (!(got == expected)) {
                        std::cerr << "Return type mismatch: function returns '" << typeToString(expected)
                                  << "' but got '" << typeToString(got) << "'\n";
                        exit(EXIT_FAILURE);
                    }
                }
                else if (expected.kind != node::TypeKind::Void) {
                    std::cerr << "Missing return value: function must return '"
                              << typeToString(expected) << "'\n";
                    exit(EXIT_FAILURE);
                }
            }
            // A call used as a bare statement (e.g. `add(1,2);`). Same validation as the
            // TermCall arm above, reusing the shared helper; the return type (if any) is
            // simply discarded rather than written onto a node - a StmtCall has no `type`
            // field to write it into.
            void operator()(const node::StmtCall* stmtCall) const {
                tc->requireValidCall(stmtCall->term);
            }
        };
        std::visit(stmtVisitor{this}, stmt->varStmt);
    }

    // v1 caps functions at 6 parameters - beyond that there aren't enough
    // argument-passing registers (rdi/rsi/rdx/rcx/r8/r9) and stack-passed args are a
    // deferred extension (§11.1), so it's rejected here rather than silently
    // mis-compiling in code gen.
    static constexpr size_t kMaxParams = 6;


    // Pre-pass: registers every function's signature *before* any body is checked.
    // Because every call site (§4.2/§11.3) looks the callee up in this fully
    // populated table rather than walking the AST in textual order, forward
    // references and mutual recursion work with no special-casing anywhere else.
    void registerFunctionSignatures(const std::vector<node::Function*>& functions) {
        for (const auto& func : functions) {
            if (!func->ident.value.has_value()) {
                std::cerr << "Function identifier is missing value\n";
                exit(EXIT_FAILURE);
            }
            // func->ident.value is already namespace-qualified ("ns/name") by
            // Parser::qualifyCurrentNamespaceIdentifier - decode it back into the bare
            // name + namespace so the stored signature matches the (ns, name) keys a
            // call site looks up (see requireValidCall below).
            const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                func->ident.value.value(),
                func->ident._namespace
            );

            if (func->params.size() > kMaxParams) {
                std::cerr << "Function '" << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                          << "' declares " << func->params.size() << " parameters; v1 supports at most "
                          << kMaxParams << " on line: " << func->ident.lineNum
                          << " in file " << func->ident.fileName << "\n";
                exit(EXIT_FAILURE);
            }

            auto funcSig = FunctionSignature{
                .name = resolved.name,
                ._namespace = resolved.ns,
                .returnType = *func->returnType
            };
            for (const auto& param : func->params) {
                funcSig.paramTypes.push_back(*param.type);
            }

            //Check for duplicate function signatures
            for (const auto& existingFuncSig : _functionSignatures) {
                if (existingFuncSig.name == funcSig.name && existingFuncSig._namespace == funcSig._namespace) {
                    std::cerr << "Duplicate function signature: "
                              << ident::composeQualifiedIdentifier(funcSig._namespace, funcSig.name)
                              << " on line: " << func->ident.lineNum << " in file " << func->ident.fileName << "\n";
                    exit(EXIT_FAILURE);
                }
            }
            _functionSignatures.push_back(funcSig);
        }
    }

    // checkFunction() body-checks one function in isolation - per the "functions are
    // fully isolated" decision (§11), a body sees only its own params and locals,
    // never top-level globals or another function's locals.
    void checkFunction(const node::Function* fn) {
        if (!fn->ident.value.has_value()) {
            std::cerr << "Function identifier is missing value\n";
            exit(EXIT_FAILURE);
        }
        const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
            fn->ident.value.value(),
            fn->ident._namespace
        );

        // Swap the whole symbol table out for a fresh, empty one for the duration of
        // this function's body, then restore whatever was there before (top-level
        // globals, or - conceptually, though v1 has no nested functions - an
        // enclosing function's own isolated table) once we're done. This is the
        // mechanism that makes isolation real: lookupSymbol/requireDeclared below can
        // only ever see what's in _symbols "right now".
        std::vector<Symbol> savedSymbols = std::move(_symbols);
        std::vector<size_t> savedScopeMarks = std::move(_scopeMarks);
        std::vector<Symbol> savedConstants = std::move(_consts);
        _symbols.clear();
        _scopeMarks.clear();
        _consts.clear();

        // Likewise stash/restore the "am I in a function, and what must it return"
        // state so StmtReturn's checks are scoped to *this* function's body only.
        const std::optional<node::Type> savedReturnType = _currentFunctionReturnType;
        const bool savedInFunction = _inFunction;
        _currentFunctionReturnType = *fn->returnType;
        _inFunction = true;

        // Params and body share one scope mark (mirrors CodeGen::genFunction's single
        // frame in §11.4) - it's popped in one shot below rather than needing a
        // separate mark per nested block, since the whole function is being torn down
        // together anyway.
        beginScope();
        for (const auto& param : fn->params) {
            if (!param.ident.value.has_value()) {
                std::cerr << "Parameter identifier is missing value\n";
                exit(EXIT_FAILURE);
            }
            const ident::ResolvedIdent paramResolved = ident::decodeQualifiedIdentifier(
                param.ident.value.value(),
                param.ident._namespace
            );
            if (lookupSymbol(paramResolved.ns, paramResolved.name).has_value()) {
                std::cerr << "Duplicate parameter name '" << ident::composeQualifiedIdentifier(paramResolved.ns, paramResolved.name)
                          << "' in function '" << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                          << "' on line: " << param.ident.lineNum << " in file " << param.ident.fileName << "\n";
                exit(EXIT_FAILURE);
            }
            if (isParamConst(&param)) {
                _consts.push_back(Symbol{
                    .name = paramResolved.name,
                    ._namespace = paramResolved.ns,
                    .type = *param.type,
                });
            }
            else {
                _symbols.push_back(Symbol{
                .name = paramResolved.name,
                ._namespace = paramResolved.ns,
                .type = *param.type,
            });
            }
        }

        // Missing-return check via real reachability analysis (scopeAlwaysDiverges,
        // defined in the private section below): a non-void function must return (or
        // exit(...)) on every path through its body, not merely have `return` as its
        // textually last statement - so `if(c){return a;}else{return b;}` is accepted
        // even with nothing after it, and an `if` with no covering `else` is still
        // correctly rejected since its condition-false path falls straight through.
        if (fn->returnType->kind != node::TypeKind::Void && !scopeAlwaysDiverges(fn->scope)) {
            std::cerr << "Function '" << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                      << "' does not return (or exit) on all code paths (declared return type '"
                      << typeKindToString(fn->returnType->kind) << "') on line: "
                      << fn->ident.lineNum << " in file " << fn->ident.fileName << "\n";
            exit(EXIT_FAILURE);
        }

        // Body statements are checked directly against the function's own scope mark
        // (not through the Scope visitor, which would push a second, redundant mark) -
        // any nested `{ ... }` block *inside* the body still gets its own mark via the
        // ordinary Scope arm in checkStmt.
        for (const auto& stmt : fn->scope->stmts) {
            checkStmt(stmt);
        }
        endScope();

        // Restore the caller's view of the world exactly as it was before this call.
        _symbols = std::move(savedSymbols);
        _scopeMarks = std::move(savedScopeMarks);
        _currentFunctionReturnType = savedReturnType;
        _inFunction = savedInFunction;
        _consts = std::move(savedConstants);
    }

    void checkProgram() {
        // Registering every signature first is what lets a call - anywhere, including
        // one textually before its callee, or two functions calling each other - be
        // checked against a complete table regardless of declaration order.
        registerFunctionSignatures(_prog.functions);
        for (const auto& stmt : _prog.stmts) {
            checkStmt(stmt);
        }
        for (const auto& func : _prog.functions) {
            checkFunction(func);
        }
    }

private:

    static bool isParamConst(const node::Param* param) {
        return param->ident.isConst;
    }

    static bool isVarConst(const Token &ident) {
        return ident.isConst;
    }

    static bool isVarGlobal(const Token &ident) {
        return ident.isGlobal;
    }

    static std::optional<Symbol> lookupSymbolIn(const std::vector<Symbol>& symbols, const std::string& ns, const std::string& name) {
        auto it = std::find_if(symbols.begin(), symbols.end(),
            [&](const Symbol& sym) { return sym.name == name && sym._namespace == ns; });
        if (it != symbols.end()) {
            return *it;
        }
        return {};
    }

    // if/elif conditions accept bool (true/false) or any integer width (nonzero = true,
    // 0 = false) - delegates the "is this an integer kind" question to node::isIntegerKind
    // (parser.hpp) so this stays in sync automatically if another width is ever added there.
    static bool isConditionType(node::TypeKind kind) {
        return kind == node::TypeKind::Bool || node::isIntegerKind(kind);
    }

    // Real (if simple) reachability analysis for the "does this function return on
    // every path" check in checkFunction(): these four mutually-recursive helpers
    // answer "is executing this construct guaranteed to hit a `return` or `exit(...)`
    // before control could fall through past it?" purely from AST shape - they don't
    // need any checker state, hence `static`. exit(...) counts as diverging because it
    // halts the whole process; the function's epilogue is never reached through that
    // path, so it's just as safe as an explicit `return` there.

    static bool ifPredAlwaysDiverges(const node::IfPred* ifPred) {
        struct visitor {
            bool operator()(const node::IfPredElIf* elif) const {
                if (!scopeAlwaysDiverges(elif->scope)) return false;
                // No further elif/else after this one means the condition-false path
                // (falling past this elif) has nothing behind it to catch it.
                if (!elif->_IfPred.has_value()) return false;
                return ifPredAlwaysDiverges(elif->_IfPred.value());
            }
            bool operator()(const node::IfPredElse* else_) const {
                return scopeAlwaysDiverges(else_->scope);
            }
        };
        return std::visit(visitor{}, ifPred->varIfPred);
    }

    // An `if` only diverges on every path if its "then" branch diverges AND there is
    // an elif/else chain that is itself exhaustive-and-diverging - with no `else` at
    // all, the condition-false path just falls straight through regardless of what
    // the "then" branch does.
    static bool ifStmtAlwaysDiverges(const node::StmtIf* ifStmt) {
        if (!scopeAlwaysDiverges(ifStmt->scope)) return false;
        if (!ifStmt->_IfPred.has_value()) return false;
        return ifPredAlwaysDiverges(ifStmt->_IfPred.value());
    }

    static bool stmtAlwaysDiverges(const node::Stmt* stmt) {
        struct visitor {
            bool operator()(const node::StmtReturn*) const { return true; }
            bool operator()(const node::StmtExit*)   const { return true; }
            bool operator()(const node::Scope* scope)   const { return scopeAlwaysDiverges(scope); }
            bool operator()(const node::StmtIf* ifStmt) const { return ifStmtAlwaysDiverges(ifStmt); }
            bool operator()(const node::StmtLet*)    const { return false; }
            bool operator()(const node::StmtAssign*) const { return false; }
            bool operator()(const node::StmtCall*)   const { return false; }
            bool operator()(const node::StmtDerefAssign*) const { return false; }
        };
        return std::visit(visitor{}, stmt->varStmt);
    }

    // A sequence of statements always diverges iff any one of them does - statements
    // run in strict order with no branching between them, so once an always-diverging
    // statement is reached, nothing textually after it can ever execute.
    static bool scopeAlwaysDiverges(const node::Scope* scope) {
        return std::ranges::any_of(scope->stmts, stmtAlwaysDiverges);
    }

    static bool catchOutOfRangeLiteral(long long value, node::TypeKind target) {
        int64_t lo, hi;
        node::integerRangeBounds(target, lo, hi);
        if (value < lo || value > hi) {
            std::cerr << "Literal " << value << " is out of range for type '"
                      << typeKindToString(target) << "'\n";
            exit(EXIT_FAILURE);
        }
        return true;
    }

    // true+out only when `expr` is, syntactically, directly a bare int literal (e.g. `5`)
    // or a unary negation wrapping one (e.g. `-5`) - exactly one level deep. Anything else
    // (a binary expression, an identifier, a function call, a parenthesized expression, or
    // even `--5`/`-(5)`) returns false. This is deliberately shallow: per the "exact-width
    // match required" decision (§12), only a literal written directly at this syntactic
    // position is ever allowed to narrow/widen to match an operand's width - a *variable*
    // never silently changes width no matter what value it happens to hold at compile time.
    // Parses `text` (a token's literal digit string, always unsigned) as the magnitude of
    // a signed 64-bit literal and folds in `negative`. Two failure modes are both reported
    // as a hard compile error and exit(), rather than silently truncating: `text` itself
    // may have more digits than even an *unsigned* 64-bit value can hold (std::stoull's own
    // out_of_range), or it may fit in 64 bits unsigned but still exceed the signed range
    // available to its sign - note the asymmetric bound, since INT64_MIN's magnitude
    // (2^63) is one past INT64_MAX (2^63 - 1), so a negative literal gets one more value
    // than a positive one.
    static long long parseSignedInt64Literal(const std::string& text, bool negative) {
        unsigned long long magnitude;
        try {
            magnitude = std::stoull(text);
        } catch (const std::out_of_range&) {
            std::cerr << "Integer literal " << (negative ? "-" : "") << text
                      << " is out of range for a 64-bit integer\n";
            exit(EXIT_FAILURE);
        }

        constexpr unsigned long long maxPositive = 9223372036854775807ULL; // INT64_MAX
        constexpr unsigned long long maxNegative = 9223372036854775808ULL; // |INT64_MIN|
        if (magnitude > (negative ? maxNegative : maxPositive)) {
            std::cerr << "Integer literal " << (negative ? "-" : "") << text
                      << " is out of range for a 64-bit integer\n";
            exit(EXIT_FAILURE);
        }

        return negative ? -static_cast<long long>(magnitude) : static_cast<long long>(magnitude);
    }

    static bool tryGetLiteralValue(node::Expr* expr, long long& out) {
        // expr->varExpr must itself be a bare Term (not a BinaryExpr) for this to have any
        // chance of being a literal at all.
        auto* termPtr = std::get_if<node::Term*>(&expr->varExpr);
        if (!termPtr) return false;
        node::Term* term = *termPtr;
        // Case 1: a direct int literal, e.g. "5" or "300" - its decoded decimal text sits
        // on the token itself (see Tokenizer's numeric-literal handling).
        if (auto* intLit = std::get_if<node::TermIntLit*>(&term->varTerm)) {
            if (!(*intLit)->int_lit.value.has_value()) return false;
            out = parseSignedInt64Literal((*intLit)->int_lit.value.value(), false);
            return true;
        }

        // Case 2: a unary negation of a direct int literal, e.g. "-5" or "-300". Only one
        // level of TermNegate is unwrapped - a double negation or a negated parenthesized
        // expression does not count as "bare" and falls through to `return false` below.
        if (auto* neg = std::get_if<node::TermNegate*>(&term->varTerm)) {
            if (auto* innerIntLit = std::get_if<node::TermIntLit*>(&(*neg)->term->varTerm)) {
                if (!(*innerIntLit)->int_lit.value.has_value()) return false;
                out = parseSignedInt64Literal((*innerIntLit)->int_lit.value.value(), true);
                return true;
            }
        }

        return false;
    }

    // Attempts to make `expr`'s resolved type exactly `target`. Used at every site that
    // compares an integer-typed expression against some other integer type it must match
    // (a `let` annotation, an existing variable on assignment, a call argument's declared
    // parameter type, a `return` value against the function's declared return type).
    // Succeeds in exactly two cases: the type already matches (nothing to do), or `expr` is
    // a bare/negated integer literal (per tryGetLiteralValue above) whose value fits within
    // `target`'s range, in which case the literal's type is rewritten in place to `target`.
    // A *non-literal* integer expression of a different width (e.g. passing an `int32`
    // variable where `int8` is expected) is never silently converted - that stays a hard
    // compile error, which the caller reports itself using its own, more specific message
    // when this helper returns false.
    static bool coerceIntegerExprTo(node::Expr* expr, node::TypeKind target) {

        // 1. Already the right type - nothing to coerce. Excludes Pointer
        // deliberately: this function only ever receives a bare TypeKind,
        // never a full Type, so for Pointer it has no pointee to compare -
        // a flat `Pointer == Pointer` match here would wrongly report
        // success for e.g. int8* vs int32*, regardless of pointee. Letting
        // this fall through to step 2's isIntegerKind guard (Pointer is not
        // an integer kind) means it always returns false for pointers,
        // leaving the full Type::operator== comparison as the caller's own
        // job - which is the only place that actually has the pointee to
        // compare.
        if (expr->type.kind == target && target != node::TypeKind::Pointer) {
            node::integerWidthInfo info = node::integerWidthInfo::integer_Width_Info(target);

            return true;
        }

        // 2. Only ever coerce between integer kinds; a bool/char/void/custom mismatch is
        // always the caller's problem to report as-is, never something this helper rewrites.
        if (!node::isIntegerKind(expr->type.kind) || !node::isIntegerKind(target)) return false;

        // 3. The generic `int` target is just the 64-bit width under another name, so
        // *any* other integer kind - int8/int16/int32/int64, literal or not - always fits
        // inside it with no range check needed; widen unconditionally. This is narrower
        // than it sounds: it only fires when `int` (not e.g. `int64`) is the target, so a
        // mismatch between two explicit, differently-sized widths is still a hard error
        // below unless one side is a bare literal.
        if (target == node::TypeKind::Int) {
            expr->type.kind = target;
            if (auto* termPtr = std::get_if<node::Term*>(&expr->varExpr)) {
                (*termPtr)->type.kind = target;
            }
            return true;
        }

        // 4. Only a bare (or bare-negated) literal may change width; any other non-literal
        // expression of a mismatched width is a hard, non-negotiable mismatch.
        long long value;
        if (!tryGetLiteralValue(expr, value)) return false;

        // 5. In-range check against the target width's signed bounds. Every call site that
        // reaches this point has already committed to "coercion is the right move here", so
        // an out-of-range literal is reported and the compiler halts right here, rather than
        // falling back to the caller's generic type-mismatch message.
        int64_t lo, hi;
        node::integerRangeBounds(target, lo, hi);
        if (value < lo || value > hi) {
            std::cerr << "Literal " << value << " is out of range for type '"
                      << typeKindToString(target) << "' (valid range " << lo << " to " << hi
                      << ")\n";
            exit(EXIT_FAILURE);
        }

        // 6. In range - adopt `target` as this literal's type. Both the Expr node and its
        // underlying Term node are updated: checkExpr's `Term*` visitor arm copies
        // term->type up onto expr->type the moment the term is checked (see exprVisitor
        // above), so any later re-read of either node must consistently see `target`.
        expr->type.kind = target;
        if (auto* termPtr = std::get_if<node::Term*>(&expr->varExpr)) {
            (*termPtr)->type.kind = target;
        }
        return true;
    }

    // Arithmetic binary ops (+ - * /): both operands must be some integer kind. If their
    // widths differ, give whichever side is a bare literal one chance to adopt the other
    // side's width via coerceIntegerExprTo before declaring a hard mismatch - this is what
    // makes `int8Var + 1` and similar "variable combined with a literal" expressions work
    // without allowing two differently-typed *variables* to silently mix. The result takes
    // on the (now-matching) operand width rather than hardcoding `Int`, so e.g.
    // `int8Var + 1` stays an `int8`-typed expression.
    node::Type checkArithmeticOperands(node::Expr* lhs, node::Expr* rhs, const std::string& op) {
        checkExpr(lhs);
        checkExpr(rhs);
        if (!node::isIntegerKind(lhs->type.kind) || !node::isIntegerKind(rhs->type.kind)) {
            std::cerr << "Binary '" << op << "' requires int operands, got '"
                       << typeKindToString(lhs->type.kind) << "' and '"
                       << typeKindToString(rhs->type.kind) << "'\n";
            exit(EXIT_FAILURE);
        }
        if (lhs->type.kind != rhs->type.kind
            && !coerceIntegerExprTo(lhs, rhs->type.kind)
            && !coerceIntegerExprTo(rhs, lhs->type.kind)) {
            std::cerr << "Binary '" << op << "' requires operands of the same integer width, got '"
                       << typeKindToString(lhs->type.kind) << "' and '"
                       << typeKindToString(rhs->type.kind) << "'\n";
            exit(EXIT_FAILURE);
        }
        return node::Type{lhs->type.kind};
    }

    // Comparison ops (v1): both operands must be some integer kind (same width-coercion
    // rule as checkArithmeticOperands above); result is always `bool` regardless of the
    // operands' common width.
    node::Type checkComparisonOperands(node::Expr* lhs, node::Expr* rhs, const std::string& op) {
        checkExpr(lhs);
        checkExpr(rhs);
        if (!node::isIntegerKind(lhs->type.kind) || !node::isIntegerKind(rhs->type.kind)) {
            std::cerr << "Binary '" << op << "' requires int operands, got '"
                       << typeKindToString(lhs->type.kind) << "' and '"
                       << typeKindToString(rhs->type.kind) << "'\n";
            exit(EXIT_FAILURE);
        }
        if (lhs->type.kind != rhs->type.kind
            && !coerceIntegerExprTo(lhs, rhs->type.kind)
            && !coerceIntegerExprTo(rhs, lhs->type.kind)) {
            std::cerr << "Binary '" << op << "' requires operands of the same integer width, got '"
                       << typeKindToString(lhs->type.kind) << "' and '"
                       << typeKindToString(rhs->type.kind) << "'\n";
            exit(EXIT_FAILURE);
        }
        return node::Type{node::TypeKind::Bool};
    }

    // Innermost-first lookup so shadowing in nested scopes resolves correctly.
    [[nodiscard]] std::optional<node::Type> lookupSymbol(const std::string& ns, const std::string& name) const {
        for (auto it = _symbols.rbegin(); it != _symbols.rend(); ++it) {
            if (it->name == name && it->_namespace == ns) {
                return it->type;
            }
        }
        for (auto it = _consts.rbegin(); it != _consts.rend(); ++it) {
            if (it->name == name && it->_namespace == ns) {
                return it->type;
            }
        }
        // Globals are visible from every namespace by design (that's the point of
        // `global`) - matched by name alone, ignoring the caller's `ns`. Every entry
        // in _globals/_globalConsts always carries ident::GLOBAL_NAMESPACE (see
        // StmtLet above), so this check is really just "is it a global named `name`".
        for (auto it = _globals.rbegin(); it != _globals.rend(); ++it) {
            if (it->name == name && it->_namespace == ident::GLOBAL_NAMESPACE) {
                return it->type;
            }
        }
        for (auto it = _globalConsts.rbegin(); it != _globalConsts.rend(); ++it) {
            if (it->name == name && it->_namespace == ident::GLOBAL_NAMESPACE) {
                return it->type;
            }
        }
        return {};
    }

    void requireDeclared(const ident::ResolvedIdent& resolved, const Token& at) const {
        if (!lookupSymbol(resolved.ns, resolved.name).has_value()) {
            std::cerr << "Identifier: " << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                       << " is not declared on line: " << at.lineNum << " in file " << at.fileName << "\n";
            exit(EXIT_FAILURE);
        }
    }

    // Linear search mirrors lookupSymbol - the function count in any real program is
    // small, so this stays simple rather than reaching for a hash map keyed on (ns, name).
    [[nodiscard]] std::optional<FunctionSignature> lookupFunctionSignature(const std::string& ns, const std::string& name) const {
        for (const auto& sig : _functionSignatures) {
            if (sig.name == name && sig._namespace == ns) {
                return sig;
            }
        }
        return {};
    }

    // Shared by both call sites (TermCall, used as an expression, and StmtCall, used
    // as a bare statement): resolves the callee, and checks its argument list against
    // the declared parameter count/types, type-checking each argument expression along
    // the way (so `add(1, undeclaredVar)` still reports the undeclared-identifier error
    // from inside checkExpr, not just an argument-type mismatch). Returns the matched
    // signature so callers needing the return type (TermCall) can use it, while callers
    // that don't (StmtCall) simply discard it.
    const FunctionSignature& requireValidCall(const node::TermCall* call) {
        if (!call->ident.value.has_value()) {
            std::cerr << "Call target is missing an identifier value\n";
            exit(EXIT_FAILURE);
        }
        const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
            call->ident.value.value(),
            call->ident._namespace
        );
        const std::optional<FunctionSignature> sig = lookupFunctionSignature(resolved.ns, resolved.name);
        if (!sig.has_value()) {
            std::cerr << "Call to undeclared function '" << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                      << "' on line: " << call->ident.lineNum << " in file " << call->ident.fileName << "\n";
            exit(EXIT_FAILURE);
        }

        if (call->args.size() != sig->paramTypes.size()) {
            std::cerr << "Function '" << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                      << "' expects " << sig->paramTypes.size() << " argument(s), got " << call->args.size()
                      << " on line: " << call->ident.lineNum << " in file " << call->ident.fileName << "\n";
            exit(EXIT_FAILURE);
        }
        for (size_t i = 0; i < call->args.size(); ++i) {
            checkExpr(call->args[i]);
            // Let a bare (possibly negated) integer literal argument narrow/widen to the
            // declared parameter's width (e.g. passing `5` where an `int8` is expected)
            // before comparing - mutates call->args[i]->type in place on success so the
            // check below then sees them as equal.
            coerceIntegerExprTo(call->args[i], sig->paramTypes[i].kind);
            // Full-Type comparison (not just .kind) - catches e.g. passing an
            // int8* argument where int32* is declared, which a bare-kind
            // comparison would miss (both just read as "Pointer").
            if (!(call->args[i]->type == sig->paramTypes[i])) {
                std::cerr << "Argument " << (i + 1) << " to function '"
                          << ident::composeQualifiedIdentifier(resolved.ns, resolved.name)
                          << "' has type '" << typeToString(call->args[i]->type)
                          << "' but expected '" << typeToString(sig->paramTypes[i])
                          << "' on line: " << call->ident.lineNum << " in file " << call->ident.fileName << "\n";
                exit(EXIT_FAILURE);
            }
        }

        // Cache the match in _functionSignatures so the returned reference stays valid
        // for the caller (the vector itself is never mutated after registerFunctionSignatures runs).
        return *std::find_if(_functionSignatures.begin(), _functionSignatures.end(), [&](const FunctionSignature& s) {
            return s.name == resolved.name && s._namespace == resolved.ns;
        });
    }

    // Mirrors CodeGen::beginScope / endScope (minus the assembly emission):
    // shadowing/declared-ness is resolved via _symbols, popped back to the
    // mark when the scope ends.
    void beginScope() {
        _scopeMarks.push_back(_symbols.size());
    }

    void endScope() {
        size_t popCount = _symbols.size() - _scopeMarks.back();
        for (size_t i = 0; i < popCount; ++i) {
            _symbols.pop_back();
        }
        _scopeMarks.pop_back();
    }

    // Mirrors CodeGen::resolveNamespace so the checker and code gen agree
    // byte-for-byte on how a `ns::sub::name` path is flattened to a key.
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

    static std::string typeKindToString(node::TypeKind kind) {
        switch (kind) {
            case node::TypeKind::Int:    return "int";
            case node::TypeKind::Int_64: return "int64";
            case node::TypeKind::Int_32: return "int32";
            case node::TypeKind::Int_16: return "int16";
            case node::TypeKind::Int_8:  return "int8";
            case node::TypeKind::Char:   return "char";
            case node::TypeKind::Bool:   return "bool";
            case node::TypeKind::Void:   return "void";
            case node::TypeKind::Pointer: return "pointer";
            default:                     return "<unresolved>";
        }
    }

    // Strict superset of typeKindToString: renders a fully-resolved Type,
    // recursing through a pointer's pointee to produce e.g. "int8*"/"int8**"
    // instead of the bare "pointer" fallback typeKindToString must use when
    // only an enum value is in hand. Falls back to typeKindToString for
    // every non-pointer kind. Duplicated from parser.hpp's own copy, same
    // precedent as typeKindToString itself (and resolveNamespace) already
    // being duplicated rather than shared across these files.
    static std::string typeToString(const node::Type& type) {
        if (type.kind == node::TypeKind::Pointer) {
            return typeToString(*type.pointee) + "*";
        }
        return typeKindToString(type.kind);
    }

    node::Program _prog;
    std::vector<Symbol> _symbols;
    std::vector<Symbol> _globals;
    std::vector<Symbol> _consts;
    std::vector<Symbol> _globalConsts;
    std::vector<size_t> _scopeMarks;
    std::vector<CustomType> _customTypes;
    std::vector<FunctionSignature> _functionSignatures;

    // Set by checkFunction() for the duration of one function body, and restored
    // afterwards (see the save/restore there) - StmtReturn reads these to validate
    // `return` is only used inside a function and matches the declared return type.
    std::optional<node::Type> _currentFunctionReturnType {};
    bool _inFunction = false;
};

#endif //OXYGEN_TYPECHECK_HPP
