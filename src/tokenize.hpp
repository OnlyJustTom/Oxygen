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
    t_exit,
    t_int_lit,
    t_semi,
    t_openParen,
    t_closeParen,
    t_ident,
    t_let,
    t_equal,
    t_inc,
    t_less,
    t_greater,
};


struct Token {
    TokenType type;
    std::optional<std::string> value {};
    int lineNum;
    std::string fileName {};
};


class Tokenizer {
    public:
    explicit inline Tokenizer(std::string src, std::string fileName)
        : _src(std::move(src))
        , _fileName(std::move(fileName)){
     }

    inline std::vector<Token> tokenize() {
         std::string buf;
         std::vector<Token> rawTokens;
        _lineNum = 1;
         while (peekChar().has_value()) {
             if (std::isalpha(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isalnum(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 if (buf == "exit") {
                     rawTokens.push_back(Token{.type = TokenType::t_exit, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "let") {
                     rawTokens.push_back(Token{.type = TokenType::t_let, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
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
                         rawTokens.push_back(Token{.type = TokenType::t_inc, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                         buf.clear();
                     } else {
                         std::cerr << "Expected '>' to close include statement on line: " << _lineNum << " in file: " << _fileName << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     continue;
                 }
                 else {
                     rawTokens.push_back(Token{.type = TokenType::t_ident, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
             }
             else if (std::isdigit(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isdigit(peekChar().value())) {
                     buf.push_back(consumeChar());
                 }
                 rawTokens.push_back(Token{.type = TokenType::t_int_lit, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 buf.clear();
             }
             else if (peekChar().value() == '(') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::t_openParen, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
             }
             else if (peekChar().value() == ')') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::t_closeParen, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
             }
             else if (peekChar().value() == ';') {
                 rawTokens.push_back(Token{.type = TokenType::t_semi, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '\r' || peekChar().value() == '\n') {
                 const char newline = consumeChar();
                 if (newline == '\r' && peekChar().has_value() && peekChar().value() == '\n') {
                     consumeChar();
                 }
                 _lineNum++;
                 continue;
             }
             else if(std::isspace(peekChar().value())) {
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '=') {
                 rawTokens.push_back(Token{.type = TokenType::t_equal, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '>') {
                 rawTokens.push_back(Token{.type = TokenType::t_greater, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '<') {
                 rawTokens.push_back(Token{.type = TokenType::t_less, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
         }
        //Check for include statements and recursively tokenise them
        std::vector<Token> processedTokens;
        for (int i = 0; i < rawTokens.size(); i++) {
            if (rawTokens[i].type == TokenType::t_inc) {
                if (rawTokens[i].value.has_value()) {
                    std::string pathToFile = rawTokens[i].value.value();
                    Tokenizer tokenizer(readFile(pathToFile), rawTokens[i].value.value());
                    std::vector<Token> includedTokens = tokenizer.tokenize();
                    processedTokens.insert(processedTokens.end(), includedTokens.begin(), includedTokens.end());
                } else {
                    std::cerr << "Missing or wrong file path" << std::endl;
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
        const std::string _fileName;
        size_t _cIndex = 0;
        size_t _lineNum = 1;

};

#endif //OXYGEN_TOKENIZE_H
