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
    semi,
    openParen,
    closeParen,
    ident,
    let,
    equal,
    //inc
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
         while (peekChar().has_value()) {
             if (std::isalpha(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isalnum(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 if (buf == "exit") {
                     tokens.push_back(Token{.type = TokenType::exit});
                     buf.clear();
                     continue;
                 }
                 if (buf == "let") {
                     tokens.push_back(Token{.type = TokenType::let});
                     buf.clear();
                     continue;
                 }
                 else {
                     tokens.push_back(Token{.type = TokenType::ident, .value = buf});
                     buf.clear();
                     continue;
                 }
             }
             else if (std::isdigit(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isdigit(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 tokens.push_back(Token{.type = TokenType::int_lit, .value = buf});
                 buf.clear();
             }
             else if (peekChar().value() == '(') {
                 consumeChar();
                 tokens.push_back(Token{.type = TokenType::openParen});
             }
             else if (peekChar().value() == ')') {
                 consumeChar();
                 tokens.push_back(Token{.type = TokenType::closeParen});
             }
             else if (peekChar().value() == ';') {
                 tokens.push_back(Token{.type = TokenType::semi});
                 consumeChar();
                 continue;
             }
             else if(std::isspace(peekChar().value())) {
                 consumeChar();
                 continue;
             }

             else if (peekChar().value() == '=') {
                 tokens.push_back(Token{.type = TokenType::equal});
                 consumeChar();
                 continue;
             }
         }
         _cIndex = 0;
         return tokens;
     }

    private:

        [[nodiscard]] inline std::optional<char> peekChar(int offset = 0) const {
            if (_cIndex + offset >= _src.length()) {
                return std::nullopt;
            }
            else {
                return _src.at(_cIndex + offset);
            }
        }

        inline char consumeChar() {
            return _src.at(_cIndex++);
        }

        const std::string _src;
        size_t _cIndex = 0;

};

#endif //OXYGEN_TOKENIZE_H
