//
// Created by tfdel on 26/07/2026.
//
#pragma once

#include "./tokenize.hpp"

#ifndef OXYGEN_PARSER_HPP
#define OXYGEN_PARSER_HPP

namespace node {
    struct Expr {
        Token int_lit;
    };

    struct Exit {
        Expr expr;
    };

}

class Parser {
public:
    inline explicit Parser(const std::vector<Token>& tokens)
        : _tokens(std::move(tokens)) {}


    std::optional<node::Expr> parseExpr() {
        if (peakToken().has_value() && peakToken().value().type == TokenType::int_lit) {
            return node::Expr{
                .int_lit = consumeToken()
            };
        }
        else {
            return {};
        }
    }

    std::optional<node::Exit> parse() {
        std::optional<node::Exit> exitNode;

        while (peakToken().has_value()) {
            if (peakToken().value().type == TokenType::exit) {
                consumeToken();
                if (auto nodeExpr = parseExpr()) {
                    exitNode = node::Exit{.expr = nodeExpr.value()};
                }
                if (peakToken().has_value() && peakToken().value().type == TokenType::semi) {
                    consumeToken();
                }
                else {
                    std::cerr << "Invalid expression" << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
        }
        _cIndex = 0;
        return exitNode;
    }

private:
    [[nodiscard]] inline std::optional<Token> peakToken(int ahead = 1) const {
        if (_cIndex + ahead > _tokens.size()) {
            return {};
        }
        else {
            return _tokens.at(_cIndex);
        }
    }

    inline Token consumeToken() {
        return _tokens.at(_cIndex++);
    }

    const std::vector<Token>& _tokens;
    size_t _cIndex = 0;
};

#endif //OXYGEN_PARSER_HPP
