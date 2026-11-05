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

#include "ident.hpp"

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
                const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                    termIdent->ident.value.value(),
                    termIdent->ident._namespace
                );
                auto iter = gen->findVar(resolved);
                assert(iter != gen->_vars.cend() && "typeCheck should have guaranteed this identifier is declared");
                gen->loadVarToRax(*iter);
                gen->push("rax");
            }

            void operator()(const node::TermParen* termParen) const {
                gen->genExpr(termParen->expr);
            }

            void operator()(const node::TermNamespace* termNamespace) const {
                std::string namespaceStr = CodeGen::resolveNamespace(termNamespace->ns, termNamespace->ns->lhs._namespace);
                const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
                    namespaceStr,
                    termNamespace->ns->lhs._namespace
                );
                auto iter = gen->findVar(resolved);
                assert(iter != gen->_vars.cend() && "typeCheck should have guaranteed this identifier is declared");
                gen->loadVarToRax(*iter);
                gen->push("rax");
            }

            void operator()(const node::TermCharLit* termCharLit) const {
                gen->_asmStr << "     mov rax, " << termCharLit->char_lit.value.value() << "\n";
                gen->push("rax");
            }

            void operator()(const node::TermBoolLit* termBoolLit) const {
                gen->_asmStr << "     mov rax, " << gen->decodeBoolean(termBoolLit->bool_lit.value.value()) << "\n";
                gen->push("rax");
            }

            void operator()(const node::TermNegate* termNegate) const {
                gen->genTerm(termNegate->term);
                gen->pop("rax");
                gen->_asmStr << "     neg rax\n";
                gen->push("rax");
            }

            // A call used as an expression (e.g. `exit(add(1,2));`). emitCall() leaves
            // the callee's return value in rax; push it so it behaves like any other
            // term result for the surrounding expression to consume.
            void operator()(const node::TermCall* call) const {
                gen->emitCall(call);
                gen->push("rax");
            }

            // `(Type) Expr` / `Type(Expr)` as an expression. Evaluate the operand, then
            // truncate rax down to the target width using the same zero-extend
            // convention loadVarToRax already uses for narrow variable reads, so a cast
            // and a narrow variable read behave identically at runtime.
            void operator()(const node::TermCast* cast) const {
                gen->genExpr(cast->expr);
                gen->pop("rax");
                gen->truncateRaxToWidth(cast->targetType->kind);
                gen->push("rax");
            }

            // '&' (address-of). typeCheck has already guaranteed the operand
            // is exactly a TermIdent or TermNamespace, so the lookup here is
            // the same `_vars` search the TermIdent/TermNamespace arms above
            // already do - the only difference is `lea` (compute the address)
            // instead of `loadVarToRax` (load the value at that address).
            // This is the first `lea` anywhere in this codebase; it rides on
            // the exact same varOffsetExpr addressing every other
            // read/write already depends on.
            void operator()(const node::TermAddressOf* addr) const {
                ident::ResolvedIdent resolved;
                if (auto* identTerm = std::get_if<node::TermIdent*>(&addr->term->varTerm)) {
                    if (!(*identTerm)->ident.value.has_value()) {
                        std::cerr << "Identifier is missing value\n";
                        exit(EXIT_FAILURE);
                    }
                    resolved = ident::decodeQualifiedIdentifier((*identTerm)->ident.value.value(), (*identTerm)->ident._namespace);
                }
                else if (auto* nsTerm = std::get_if<node::TermNamespace*>(&addr->term->varTerm)) {
                    std::string namespaceStr = CodeGen::resolveNamespace((*nsTerm)->ns, (*nsTerm)->ns->lhs._namespace);
                    resolved = ident::decodeQualifiedIdentifier(namespaceStr, (*nsTerm)->ns->lhs._namespace);
                }
                else {
                    std::cerr << "Internal error: '&' operand is not a variable (typeCheck should have rejected this)\n";
                    exit(EXIT_FAILURE);
                }
                auto iter = gen->findVar(resolved);
                assert(iter != gen->_vars.cend() && "typeCheck should have guaranteed this identifier is declared");
                gen->_asmStr << "     lea rax, [" << gen->varOffsetExpr(*iter) << "]\n";
                gen->push("rax");
            }

            // '*' (dereference-as-read). Evaluate the operand to get the
            // pointer *value* (an address) into rax, then read the pointee's
            // width through that address rather than through a compile-time
            // varOffsetExpr offset. Sound because typeCheck has already
            // fully resolved every Term's .type (including this one's
            // pointee) before codegen ever runs on the same AST.
            void operator()(const node::TermDeref* deref) const {
                gen->genTerm(deref->term);
                gen->pop("rax");
                gen->loadThroughPointerToRax(deref->term->type.pointee->kind);
                gen->push("rax");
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
                gen->_asmStr << "     cqo\n";
                gen->_asmStr << "     idiv rbx\n";
                gen->push("rax");
            }

            void operator()(const node::BinaryExprEquiv* binExprEquiv) const {
                gen->genExpr(binExprEquiv->rhs);
                gen->genExpr(binExprEquiv->lhs);

                gen->pop("rax");
                gen->pop("rbx");
                gen->_asmStr << "     cmp rax, rbx\n";
                gen->_asmStr << "     sete al\n";
                gen->_asmStr << "     movzx rax, al\n";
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
                gen->genScope(elsePred->scope);
                gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //Skip the enclosing if's true-branch code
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
                const ident::ResolvedIdent declared = ident::decodeQualifiedIdentifier(
                    stmtLet->ident.value.value(),
                    stmtLet->ident._namespace
                );
                // A `global` var is stored under the sentinel namespace rather than its
                // declaration-site namespace, so findVar's name-only fallback can find
                // it from any file/namespace it's referenced from - mirrors typeCheck's
                // _globals/_globalConsts (see typeCheck.hpp's StmtLet handling).
                gen->_vars.push_back({
                    .name = declared.name,
                    .stackLocation = gen->_stackSize,
                    ._namespace = stmtLet->ident.isGlobal ? ident::GLOBAL_NAMESPACE : declared.ns,
                    .type = stmtLet->resolvedType->kind
                });
                gen->genExpr(stmtLet->expr);
            }

            void operator()(const node::StmtAssign* stmtAssign) const {
                if (!stmtAssign->ident.value.has_value()) {
                    std::cerr << "Identifier is missing value\n";
                    exit(EXIT_FAILURE);
                }
                const ident::ResolvedIdent target = ident::decodeQualifiedIdentifier(
                    stmtAssign->ident.value.value(),
                    stmtAssign->ident._namespace
                );
                auto iter = gen->findVar(target);
                assert(iter != gen->_vars.cend() && "typeCheck should have guaranteed this identifier is declared");
                gen->genExpr(stmtAssign->expr); // result pushed, _stackSize++
                gen->pop("rax");                // _stackSize back to normal
                // Store rax's (width-matching sub-register's) value into the variable's
                // slot and stop there - StmtAssign is purely a statement, nothing ever
                // consumes a "result" of an assignment, so there is nothing left to push
                // back onto the operand stack. The old trailing push here was unaccounted
                // for by both `_vars` (so endScope's cleanup never popped it) and, for any
                // width narrower than 8 bytes, by `_stackSize` either: `push()` always
                // assumes a real 8-byte stack movement, but e.g. `push ax` only moves rsp
                // by 2 bytes, desyncing the software `_stackSize` counter from the real
                // stack pointer and corrupting every later top-level variable-offset
                // calculation that reads `_stackSize` (varOffsetExpr).
                gen->_asmStr << "     mov " << node::integerWidthInfo::integer_Width_Info(iter->type).sizeKeyword << " [" << gen->varOffsetExpr(*iter) << "], " << node::integerWidthInfo::integer_Width_Info(iter->type).reg <<"\n";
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
                else {
                    gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //Condition false and no elif/else: skip the true branch
                }
                gen->_asmStr << ifStmtTrueLabel << ":\n";
                gen->genScope(stmtIf->scope);
                gen->_asmStr << "     jmp " << continueProgramLabel << "\n"; //Jump to end of IF statement to continue execution
                gen->_asmStr << continueProgramLabel << ":\n";
            }

            // `return expr?;` - evaluate the value (if any) into rax, then jump straight
            // to this function's shared epilogue (mirrors StmtIf's existing
            // jump-to-common-label style) rather than duplicating the `mov rsp,rbp / pop
            // rbp / ret` sequence at every return site. Falling off the end of a void
            // function needs no special handling: the epilogue label immediately follows
            // the last body statement, so control just flows into it.
            void operator()(const node::StmtReturn* stmtReturn) const {
                if (stmtReturn->expr.has_value()) {
                    gen->genExpr(stmtReturn->expr.value());
                    gen->pop("rax");
                    // Runtime guard for a narrow return type (e.g. `: int8`): the value in
                    // rax is a full 64-bit computed result that the type checker could not
                    // range-check statically (it's not a bare literal - it may come from
                    // arithmetic on parameters, or an explicit cast like `int8(a + b)` that
                    // bypasses the normal type-mismatch check entirely by already being the
                    // declared return type). See emitReturnRangeCheck for why this can't be
                    // a hardware overflow flag off the eventual truncation.
                    gen->emitReturnRangeCheck(gen->_currentFunctionReturnType);
                }
                gen->_asmStr << "     jmp " << gen->_currentEpilogueLabel << "\n";
            }

            // A call used as a bare statement (e.g. `add(1,2);`) - same call sequence as
            // the TermCall expression case, but the return value in rax is simply left
            // alone (never pushed), since nothing consumes it.
            void operator()(const node::StmtCall* stmtCall) const {
                gen->emitCall(stmtCall->term);
            }

            // `*target = expr;` - writes through a pointer. Symmetric mirror
            // of StmtAssign's write path above: the only difference is the
            // destination address is a *runtime* value (computed by
            // evaluating `target`) sitting in a register, rather than a
            // *compile-time* varOffsetExpr offset.
            void operator()(const node::StmtDerefAssign* derefAssign) const {
                gen->genExpr(derefAssign->target); // push pointer value (an address)
                gen->genExpr(derefAssign->expr);   // push rhs value
                gen->pop("rax");                   // rhs value -> rax (matches integer_Width_Info's rax-family .reg names)
                gen->pop("rbx");                   // destination address -> rbx
                const node::TypeKind pointeeKind = derefAssign->target->type.pointee->kind;
                gen->_asmStr << "     mov " << node::integerWidthInfo::integer_Width_Info(pointeeKind).sizeKeyword
                             << " [rbx], " << node::integerWidthInfo::integer_Width_Info(pointeeKind).reg << "\n";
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

        // Function bodies are emitted after the top-level flow and its exit syscall,
        // so they're never fallen into by accident. NASM resolves a `call <label>` to a
        // label defined later in the file with no special handling (exactly like
        // StmtIf's forward-referenced `jmp` labels already do), so - unlike
        // typeCheck's signature pre-pass - no ordering step is needed here: a call
        // appearing before its callee's definition just works.
        for (const node::Function* fn : _prog.functions) {
            genFunction(fn);
        }

        return _asmStr.str();
    }

private:

    struct Var {
        std::string name;
        size_t stackLocation;
        std::string _namespace;
        node::TypeKind type;
    };

    // Every identifier lookup in codegen goes through here rather than a raw
    // std::find_if against _vars, so that a `global` variable - stored under
    // ident::GLOBAL_NAMESPACE regardless of its declaration site (see StmtLet
    // below) - resolves correctly even when referenced from a different
    // namespace/file than the one it's declared in. Mirrors typeCheck's
    // lookupSymbol: an exact (name, ns) match wins first (so a local can still
    // shadow a global of the same name), falling back to a name-only match
    // against the global namespace.
    [[nodiscard]] std::vector<Var>::const_iterator findVar(const ident::ResolvedIdent& target) const {
        auto iter = std::find_if(_vars.cbegin(), _vars.cend(), [&](const Var& var) {
            return var.name == target.name && var._namespace == target.ns;
        });
        if (iter != _vars.cend()) {
            return iter;
        }
        return std::find_if(_vars.cbegin(), _vars.cend(), [&](const Var& var) {
            return var.name == target.name && var._namespace == ident::GLOBAL_NAMESPACE;
        });
    }

    // One function body's worth of calling-convention plumbing: prologue (save the
    // caller's rbp, anchor a new one), spill each register-passed param onto the new
    // frame in declaration order, run the body, then a single shared epilogue that
    // every `return` (and simply falling off the end, for void functions) jumps to.
    //
    // Why rbp instead of the flat rsp-relative addressing everything else uses: the
    // top-level formula `[rsp + (_stackSize - stackLocation - 1)*8]` only stays valid
    // because _stackSize and the real rsp are always in lockstep in a call-free flat
    // instruction stream. `call`/`ret` breaks that - a function's own expression
    // evaluation pushes/pops scratch values that would shift a caller-relative offset
    // out from under it. Anchoring params/locals to rbp - fixed once at entry - makes
    // each variable's offset a compile-time constant, independent of whatever scratch
    // space is transiently pushed above it.
    void genFunction(const node::Function* fn) {
        if (!fn->ident.value.has_value()) {
            std::cerr << "Function identifier is missing value\n";
            exit(EXIT_FAILURE);
        }
        const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
            fn->ident.value.value(),
            fn->ident._namespace
        );
        const std::string label = ident::mangleLabel(ident::composeQualifiedIdentifier(resolved.ns, resolved.name));
        const std::string epilogueLabel = label + "_epilogue";

        // Each function gets its own fresh frame: save whatever the caller (top-level,
        // or - conceptually, though v1 has no nested functions - an enclosing
        // function) had, swap in empty state, and restore it once this function's
        // assembly is fully emitted. Mirrors TypeChecker::checkFunction's save/restore
        // of _symbols/_scopeMarks.
        std::vector<Var> savedVars = std::move(_vars);
        std::vector<size_t> savedScopes = std::move(_scopes);
        const size_t savedStackSize = _stackSize;
        const bool savedInFunctionBody = _inFunctionBody;
        const std::string savedEpilogueLabel = _currentEpilogueLabel;
        const node::TypeKind savedReturnType = _currentFunctionReturnType;

        _vars.clear();
        _scopes.clear();
        _stackSize = 0;
        _inFunctionBody = true;
        _currentEpilogueLabel = epilogueLabel;
        _currentFunctionReturnType = fn->returnType->kind;

        static constexpr const char* paramRegs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};

        _asmStr << label << ":\n";
        _asmStr << "     push rbp\n";
        _asmStr << "     mov rbp, rsp\n";
        for (size_t i = 0; i < fn->params.size(); ++i) {
            const node::Param& param = fn->params[i];
            if (!param.ident.value.has_value()) {
                std::cerr << "Parameter identifier is missing value\n";
                exit(EXIT_FAILURE);
            }
            const ident::ResolvedIdent paramResolved = ident::decodeQualifiedIdentifier(
                param.ident.value.value(),
                param.ident._namespace
            );
            // push() also increments _stackSize, so stackLocation == i here lines up
            // exactly with varOffsetExpr's rbp-relative formula below.
            push(paramRegs[i]);
            _vars.push_back({.name = paramResolved.name, .stackLocation = i, ._namespace = paramResolved.ns, .type = param.type->kind});
        }

        // Emitted directly against the frame's one scope mark rather than through
        // genScope (which would push/pop a second, redundant mark) - typeCheck's
        // checkFunction does the same for the same reason. A nested `{ ... }` block
        // *inside* the body still goes through the normal genScope path.
        for (const node::Stmt* stmt : fn->scope->stmts) {
            genStmt(stmt);
        }

        _asmStr << epilogueLabel << ":\n";
        _asmStr << "     mov rsp, rbp\n";
        _asmStr << "     pop rbp\n";
        _asmStr << "     ret\n";

        _vars = std::move(savedVars);
        _scopes = std::move(savedScopes);
        _stackSize = savedStackSize;
        _inFunctionBody = savedInFunctionBody;
        _currentEpilogueLabel = savedEpilogueLabel;
        _currentFunctionReturnType = savedReturnType;
    }

    // Shared by both call sites (TermCall, an expression, and StmtCall, a bare
    // statement): evaluates every argument left-to-right, pops them into the
    // argument-passing registers, and emits the `call`. Leaves the callee's return
    // value in rax (uninspected if the callee is void) - the caller decides whether
    // to push it (TermCall) or ignore it (StmtCall).
    void emitCall(const node::TermCall* call) {
        static constexpr const char* paramRegs[] = {"rdi", "rsi", "rdx", "rcx", "r8", "r9"};

        // Left-to-right evaluation pushes arg0 first, argN-1 last, so argN-1 sits on
        // top of the stack. Popping from i = last down to 0 therefore drains the stack
        // in the right order to land each argument in its matching register - argN-1
        // (top of stack) into paramRegs[N-1] first, ..., arg0 (now on top) into rdi last.
        for (const node::Expr* arg : call->args) {
            genExpr(arg);
        }
        for (size_t i = call->args.size(); i-- > 0;) {
            pop(paramRegs[i]);
        }

        if (!call->ident.value.has_value()) {
            std::cerr << "Call identifier is missing value\n";
            exit(EXIT_FAILURE);
        }
        const ident::ResolvedIdent resolved = ident::decodeQualifiedIdentifier(
            call->ident.value.value(),
            call->ident._namespace
        );
        const std::string label = ident::mangleLabel(ident::composeQualifiedIdentifier(resolved.ns, resolved.name));
        _asmStr << "     call " << label << "\n";
    }

    // The single formula every variable read/write goes through: rbp-relative and
    // constant for the lifetime of a function body (see genFunction's comment for
    // why), or the original rsp-relative "current stack top" formula at top level,
    // where there are no calls to break the _stackSize/rsp invariant.
    std::string varOffsetExpr(const Var& var) const {
        std::stringstream offset;
        if (_inFunctionBody) {
            offset << "rbp - " << (var.stackLocation + 1) * 8;
        }
        else {
            offset << "rsp + " << (_stackSize - var.stackLocation - 1) * 8;
        }
        return offset.str();
    }

    // Width-aware variable load into rax, shared by every read site (TermIdent and
    // TermNamespace both used to duplicate this logic inline, which is how the earlier
    // `movzx al, BYTE [...]` bug - destination same width as source, an invalid encoding -
    // slipped into one copy but not the other). x86-64 only defines `movzx` for a
    // *strictly narrower* source than destination (byte/word -> 16/32/64-bit); there is no
    // `movzx r64, r/m32` form at all, because a plain 32-bit write (e.g. `mov eax, ...`)
    // already zero-extends into the full 64-bit register as an architectural guarantee of
    // long mode - so DWORD gets its own `mov eax, ...` case rather than reusing movzx.
    void loadVarToRax(const Var& var) {
        const std::string sizeKeyword = node::integerWidthInfo::integer_Width_Info(var.type).sizeKeyword;
        if (sizeKeyword == "BYTE" || sizeKeyword == "WORD") {
            _asmStr << "     movzx rax, " << sizeKeyword << " [" << varOffsetExpr(var) << "]\n";
        }
        else if (sizeKeyword == "DWORD") {
            _asmStr << "     mov eax, DWORD [" << varOffsetExpr(var) << "]\n";
        }
        else {
            _asmStr << "     mov rax, QWORD [" << varOffsetExpr(var) << "]\n";
        }
    }

    // Width-aware read through a pointer *value* already sitting in rax (an
    // address), used by TermDeref. Exact same width-dispatch shape as
    // loadVarToRax, but keyed off `[rax]` - an address computed at runtime -
    // instead of `[varOffsetExpr(var)]`, a compile-time-known stack offset.
    // `mov eax, [eax]`/`movzx rax, BYTE [rax]`-shaped instructions (same
    // register as both the address source and the value destination) are
    // well-defined on x86-64: the effective address is computed from the
    // register's current value before the destination write happens.
    void loadThroughPointerToRax(node::TypeKind pointeeKind) {
        const std::string sizeKeyword = node::integerWidthInfo::integer_Width_Info(pointeeKind).sizeKeyword;
        if (sizeKeyword == "BYTE" || sizeKeyword == "WORD") {
            _asmStr << "     movzx rax, " << sizeKeyword << " [rax]\n";
        }
        else if (sizeKeyword == "DWORD") {
            _asmStr << "     mov eax, DWORD [rax]\n";
        }
        else {
            _asmStr << "     mov rax, QWORD [rax]\n";
        }
    }

    // Truncates an already-in-register rax value down to `kind`'s width, in place.
    // Mirrors loadVarToRax's zero-extend convention (BYTE/WORD -> movzx, DWORD's
    // "mov eax, eax" zero-extends into rax as an architectural guarantee of long
    // mode) so a cast produces the exact same bit pattern a narrow variable read
    // would. QWORD/int64/int needs no instruction - rax already holds the full
    // 64-bit value.
    void truncateRaxToWidth(node::TypeKind kind) {
        const std::string sizeKeyword = node::integerWidthInfo::integer_Width_Info(kind).sizeKeyword;
        if (sizeKeyword == "BYTE") {
            _asmStr << "     movzx rax, al\n";
        }
        else if (sizeKeyword == "WORD") {
            _asmStr << "     movzx rax, ax\n";
        }
        else if (sizeKeyword == "DWORD") {
            _asmStr << "     mov eax, eax\n";
        }
    }

    static std::string decodeBoolean(const std::string& boolStr) {
        if (boolStr == "true") {
            return "1";
        }
        else if (boolStr == "false") {
            return "0";
        }
        else {
            std::cerr << "Invalid boolean literal: " << boolStr << std::endl;
            exit(EXIT_FAILURE);
        }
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

    // Runtime guard for `return expr;` against a narrow declared return type. rax
    // holds the full 64-bit computed result; this can't be a hardware overflow
    // check on the eventual truncation instruction, because truncation (movzx
    // rax, al / ax, or mov eax, eax) is a plain bit-width operation with no concept
    // of *signedness* - e.g. 200 truncates to the byte 200 with no CPU-level
    // overflow signalled at all, since 200 fits an unsigned byte just fine; it's
    // only out of range for Oxygen's *signed* int8 (-128..127). So the check has to
    // directly compare the pre-truncation 64-bit value against the target width's
    // signed bounds instead. Int/Int_64 need no check - the full 64-bit register
    // already is that width, so nothing can ever be out of range for it.
    void emitReturnRangeCheck(node::TypeKind returnKind) {
        if (returnKind == node::TypeKind::Int || returnKind == node::TypeKind::Int_64) return;
        if (!node::isIntegerKind(returnKind)) return;

        int64_t lo, hi;
        node::integerRangeBounds(returnKind, lo, hi);
        const std::string trapLabel = createLabel();
        const std::string afterLabel = createLabel();
        _asmStr << "     cmp rax, " << hi << "\n";
        _asmStr << "     jg " << trapLabel << "\n";
        _asmStr << "     cmp rax, " << lo << "\n";
        _asmStr << "     jl " << trapLabel << "\n";
        _asmStr << "     jmp " << afterLabel << "\n";
        _asmStr << trapLabel << ":\n";
        _asmStr << "     ud2\n"; // out of range - trap (SIGILL) rather than silently truncate
        _asmStr << afterLabel << ":\n";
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

    const node::Program _prog;
    std::stringstream _asmStr;
    size_t _stackSize = 0;
    std::vector<Var> _vars = {};
    std::vector<size_t> _scopes = {};
    int _labelCounter = 0;

    // true while genFunction() is emitting one function's body - selects rbp-relative
    // addressing in varOffsetExpr() instead of the top-level rsp-relative formula.
    bool _inFunctionBody = false;
    // The label a `return` inside the function currently being generated should jump
    // to; set by genFunction() for the duration of that function's body (v1 has no
    // nested functions, so there is only ever one live at a time).
    std::string _currentEpilogueLabel;
    // The declared return type of the function currently being generated; used by
    // emitReturnRangeCheck to know which width (if any) a `return` must fit. Same
    // one-live-at-a-time lifetime as _currentEpilogueLabel above.
    node::TypeKind _currentFunctionReturnType = node::TypeKind::Void;
};

#endif //OXYGEN_CODEGEN_HPP
