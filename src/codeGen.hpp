//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include <utility>

#include "./parser.hpp"

#ifndef OXYGEN_CODEGEN_HPP
#define OXYGEN_CODEGEN_HPP

class CodeGen {
public:
    explicit inline CodeGen(node::Exit root)
        : _root(std::move(root)) {}

    [[nodiscard]] std::string codeGen() const {
        std::stringstream asmStr;
        asmStr << "global _start\n_start:\n";
        asmStr << "     mov rax, 60\n";
        asmStr << "     mov rdi, " << _root.expr.int_lit.value.value() << "\n";
        asmStr << "     syscall\n";
        return asmStr.str();
    }

private:
    const node::Exit _root;
};

#endif //OXYGEN_CODEGEN_HPP
