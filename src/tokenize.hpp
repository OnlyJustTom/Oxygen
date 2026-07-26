//
// Created by tfdel on 26/07/2026.
//

#pragma once
#ifndef OXYGEN_TOKENIZE_H
#define OXYGEN_TOKENIZE_H

#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

enum class TokenType {
    exit,
    int_lit,
    semi
};


struct Token {
    TokenType type;
    std::optional<std::string> value {};
};


class Tokenizer {
    public:
    explicit inline Tokenizer(std::string src)
        : _src(std::move(src)) {

     }

    inline std::vector<Token> tokenize() {
         std::string buf;
         std::vector<Token> tokens;
         while (peakToken().has_value()) {
             if (std::isalpha(peakToken().value())) {
                 buf.push_back(consumeToken());
                 while (peakToken().has_value() && std::isalnum(peakToken().value())) {
                     buf.push_back(consumeToken());
                 }
                 if (buf == "exit") {
                     tokens.push_back(Token{.type = TokenType::exit});
                     buf.clear();
                     continue;
                 }
                 else {
                     std::cerr << "You messed up!" << std::endl;
                     exit(EXIT_FAILURE);
                 }
             }
             else if (std::isdigit(peakToken().value())) {
                 buf.push_back(consumeToken());
                 while (peakToken().has_value() && std::isdigit(peakToken().value())) {
                     buf.push_back(consumeToken());
                 }
                 tokens.push_back(Token{.type = TokenType::int_lit, .value = buf});
                 buf.clear();
             }
             else if (peakToken().value() == ';') {
                 tokens.push_back(Token{.type = TokenType::semi});
                 consumeToken();
                 continue;
             }
             else if(std::isspace(peakToken().value())) {
                 consumeToken();
                 continue;
             }
             else {
                 std::cerr << "You messed up!" << std::endl;
                 exit(EXIT_FAILURE);
             }
         }
         _cIndex = 0;
         return tokens;
     }

    private:

        [[nodiscard]] inline std::optional<char> peakToken(int ahead = 1) const {
            if (_cIndex + ahead > _src.length()) {
                return std::nullopt;
            }
            else {
                return _src.at(_cIndex);
            }
        }

        inline char consumeToken() {
            return _src.at(_cIndex++);
        }

        const std::string _src;
        size_t _cIndex = 0;

};

#endif //OXYGEN_TOKENIZE_H
