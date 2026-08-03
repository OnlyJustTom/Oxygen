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
    inc,
    less,
    greater,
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
         std::vector<Token> rawTokens;
         while (peekChar().has_value()) {
             if (std::isalpha(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isalnum(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 if (buf == "exit") {
                     rawTokens.push_back(Token{.type = TokenType::exit});
                     buf.clear();
                     continue;
                 }
                 if (buf == "let") {
                     rawTokens.push_back(Token{.type = TokenType::let});
                     buf.clear();
                     continue;
                 }
                 //Include keyword syntax check here
                 if (buf == "include") {
                     buf.clear();
                     consumeChar(); //Consume space between include keyword and '<' char
                     consumeChar(); //Consume '<' char
                     //Gets path to header file
                     constexpr size_t MAX_PATH_LENGTH = 256;
                     while (peekChar().has_value() && peekChar().value() != '>' && buf.length() < MAX_PATH_LENGTH) {
                         buf.push_back(consumeChar());
                     }
                     if (peekChar().has_value() && peekChar().value() == '>') {
                         consumeChar(); //Consume '>'
                         rawTokens.push_back(Token{.type = TokenType::inc, .value = buf});
                         buf.clear();
                     } else {
                         std::cerr << "Expected '>' to close include statement" << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     continue;
                 }
                 else {
                     rawTokens.push_back(Token{.type = TokenType::ident, .value = buf});
                     buf.clear();
                     continue;
                 }
             }
             else if (std::isdigit(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isdigit(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 rawTokens.push_back(Token{.type = TokenType::int_lit, .value = buf});
                 buf.clear();
             }
             else if (peekChar().value() == '(') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::openParen});
             }
             else if (peekChar().value() == ')') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::closeParen});
             }
             else if (peekChar().value() == ';') {
                 rawTokens.push_back(Token{.type = TokenType::semi});
                 consumeChar();
                 continue;
             }
             else if(std::isspace(peekChar().value())) {
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '=') {
                 rawTokens.push_back(Token{.type = TokenType::equal});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '>') {
                 rawTokens.push_back(Token{.type = TokenType::greater});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '<') {
                 rawTokens.push_back(Token{.type = TokenType::less});
                 consumeChar();
                 continue;
             }
         }
        //Check for include statements and recursively tokenise them
        std::vector<Token> processedTokens;
        for (int i = 0; i < rawTokens.size(); i++) {
            if (rawTokens[i].type == TokenType::inc) {
                if (rawTokens[i].value.has_value()) {
                    std::string pathToFile = rawTokens[i].value.value();
                    Tokenizer tokenizer(readFile(pathToFile));
                    std::vector<Token> includedTokens = tokenizer.tokenize();
                    processedTokens.insert(processedTokens.end(), includedTokens.begin(), includedTokens.end());
                } else {
                    std::cerr << "Include token missing file path" << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
            else {
                processedTokens.push_back(rawTokens[i]);
            }
        }
         _cIndex = 0;
         return processedTokens;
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

        std::string readFile(const std::string& fileName) {
            std::stringstream contents;
            std::fstream file(fileName);
            contents << file.rdbuf();
            return contents.str();
        }

        const std::string _src;
        size_t _cIndex = 0;

};

#endif //OXYGEN_TOKENIZE_H
