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
#include <algorithm>



enum class TokenType {
    t_exit,
    t_int_lit,
    t_float_lit,
    t_char_lit,
    t_semi,
    t_openParen,
    t_closeParen,
    t_ident,
    t_let,
    t_equal,
    t_inc,
    t_less,
    t_greater,
    t_plus,
    t_minus,
    t_mult,
    t_div,
    t_mod,
    t_if,
    t_else,
    t_elif,
    t_while,
    t_for,
    t_scpeEntr,
    t_scopeExit,
    t_public,
    t_private,
    t_namespaceExplr,
    t_namespace,
};


inline std::optional<int> binaryPrecedence(TokenType type) {
    switch (type) {
        case TokenType::t_plus:
            return 0;
        case TokenType::t_mult:
            return 1;
        case TokenType::t_minus:
            return 0;
        case TokenType::t_div:
            return 1;
        // case TokenType::t_mod:
        //     return 2;
        default:
            return {};
    }
}

struct Token {
    TokenType type;
    std::optional<std::string> value {};
    std::string _namespace {};
    int lineNum;
    std::string fileName {};
    bool isVisible = false;
};


class Tokenizer {
    public:
    explicit inline Tokenizer(std::string src, std::string fileName, std::string mainFileName)
        : _src(std::move(src))
        , _fileName(std::move(fileName))
    , _mainFileName(std::move(mainFileName)) {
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
                     if (!std::isspace(peekChar().value())) {
                         std::cerr << "Expected space after include keyword on line: " << _lineNum << " in file: " << _fileName << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     consumeChar(); //Consume space between include keyword and '<' char
                     if (peekChar().has_value() && peekChar().value() != '<') {
                         std::cerr << "Expected '<' after include keyword on line: " << _lineNum << " in file: " << _fileName << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     consumeChar(); //Consume '<' char
                     //Gets path to header file
                     constexpr size_t MAX_PATH_LENGTH = 256;
                     while (peekChar().has_value() && peekChar().value() != '>' && buf.length() < MAX_PATH_LENGTH) {
                         buf.push_back(consumeChar()); //Allows for a max length of 256 characters for the path to the header file, if longer than this, it will cut off the rest of the path and throw an error as the file will not be found.
                     }
                     if (peekChar().has_value() && peekChar().value() == '>') {
                         consumeChar(); //Consume '>'
                         if (buf == _mainFileName) {
                             std::cerr << "Cannot include Main file as an include on line: " << _lineNum << " in file: " << _fileName << std::endl;
                             exit(EXIT_FAILURE);
                         }
                         rawTokens.push_back(Token{.type = TokenType::t_inc, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                         buf.clear();
                     } else {
                         std::cerr << "Expected '>' to close include statement on line: " << _lineNum << " in file: " << _fileName << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     continue;
                 }
                 if (buf == "if") {
                     rawTokens.push_back(Token{.type = TokenType::t_if, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "else") {
                     rawTokens.push_back(Token{.type = TokenType::t_else, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "elif") {
                     rawTokens.push_back(Token{.type = TokenType::t_elif, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "namespace") {
                    buf.clear();
                    rawTokens.push_back(Token{.type = TokenType::t_namespace, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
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
             else if (peekChar().value() == '/' && peekChar(1).has_value() && peekChar(1).value() == '/') {
                 consumeChar();
                 consumeChar();
                 while (peekChar().has_value() && peekChar().value() != '\n') {
                     consumeChar();
                 }
             }
             else if (peekChar().value() == '/' && peekChar(1).has_value() && peekChar(1).value() == '*') {
                 consumeChar(); // /
                 consumeChar(); // *
                 while (peekChar().has_value()) {
                     if (peekChar().value() == '*' && peekChar(1).has_value() && peekChar(1).value() == '/') {
                         consumeChar(); // *
                         consumeChar(); // /
                         break;
                     }
                     if (peekChar().value() == '\n') {
                         _lineNum++;
                     }
                     consumeChar();
                 }
             }
             else if (peekChar().value() == ':') {
                    if (peekChar(1).has_value() && peekChar(1).value() == ':') {
                        rawTokens.push_back(Token{.type = TokenType::t_namespaceExplr, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                        consumeChar(); // Consume first ':'
                        consumeChar(); // Consume second ':'
                        continue;
                    }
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
             else if (peekChar().value() == '+') {
                 rawTokens.push_back(Token{.type = TokenType::t_plus, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '-') {
                 rawTokens.push_back(Token{.type = TokenType::t_minus, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '*') {
                 rawTokens.push_back(Token{.type = TokenType::t_mult, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '/') {
                 rawTokens.push_back(Token{.type = TokenType::t_div, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '%') {
                 rawTokens.push_back(Token{.type = TokenType::t_mod, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '{') {
                 rawTokens.push_back(Token{.type = TokenType::t_scpeEntr, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '}') {
                 rawTokens.push_back(Token{.type = TokenType::t_scopeExit, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }

             else {
                    std::cerr << "Unexpected character: '" << peekChar().value() << "' on line: " << _lineNum << " in file: " << _fileName << std::endl;
                    exit(EXIT_FAILURE);
             }
         }
        // Collect include targets first so later identifier checks can validate against them.
        for (const Token& token : rawTokens) {
            if (token.type == TokenType::t_inc && token.value.has_value()) {
                _includedFiles.push_back(token.value.value());
            }
        }

        //Check for include statements and recursively tokenise them
        std::vector<Token> processedTokens;
        for (size_t i = 0; i < rawTokens.size(); i++) {
            if (rawTokens[i].type == TokenType::t_let && i + 1 < rawTokens.size() && rawTokens[i + 1].type == TokenType::t_ident && rawTokens[i + 1].value.has_value()) {
                const bool isIncludedName = findIncludedFile(_includedFiles, rawTokens[i + 1].value.value()).has_value();
                const bool isNamespaceReference = i + 2 < rawTokens.size() && rawTokens[i + 2].type == TokenType::t_namespaceExplr;
                if (isIncludedName && !isNamespaceReference) {
                    std::cerr << "Identifier '" << rawTokens[i + 1].value.value()
                              << "' cannot use the same name as an included file on line: "
                              << rawTokens[i + 1].lineNum << " in file: " << rawTokens[i + 1].fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
            if (rawTokens[i].type == TokenType::t_inc) {
                if (rawTokens[i].value.has_value()) {
                    std::string pathToFile = rawTokens[i].value.value();
                    Tokenizer tokenizer(readFile(pathToFile), rawTokens[i].value.value(), _mainFileName);
                    std::vector<Token> includedTokens = tokenizer.tokenize();
                    processedTokens.insert(processedTokens.end(), includedTokens.begin(), includedTokens.end());
                } else {
                    std::cerr << "Missing or wrong file path" << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
            else if (rawTokens[i].type == TokenType::t_namespace) {
                std::vector<Token> namespaceTokens = handleNamespace(rawTokens, stripFiletoRawName(rawTokens[i].fileName), i);
                processedTokens.insert(processedTokens.end(), namespaceTokens.begin(), namespaceTokens.end());
                i--; // handleNamespace advances i to the next token after the namespace block
            }
            else if (rawTokens[i].type == TokenType::t_ident &&
                     i + 1 < rawTokens.size() &&
                     rawTokens[i + 1].type == TokenType::t_namespaceExplr &&
                     rawTokens[i].value.has_value()) {
                if (auto includedFile = findIncludedFile(_includedFiles, rawTokens[i].value.value())) {
                    rawTokens[i]._namespace = stripFiletoRawName(includedFile.value());
                }
                else {
                    rawTokens[i]._namespace = stripFiletoRawName(rawTokens[i].fileName);
                }
                processedTokens.push_back(rawTokens[i]);
            }
            else {
                rawTokens[i]._namespace = stripFiletoRawName(rawTokens[i].fileName);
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

    static std::vector<Token> handleNamespace(const std::vector<Token>& rawTokens, const std::string& parentNamespace, size_t& i) {
            std::vector<Token> processedTokens = {};
            if (i + 2 >= rawTokens.size() ||
                !rawTokens[i + 1].value.has_value() ||
                rawTokens[i + 1].type != TokenType::t_ident) {
                std::cerr << "Expected namespace identifier on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                exit(EXIT_FAILURE);
            }

            const std::string namespaceName = parentNamespace + "/" + rawTokens[i + 1].value.value();
            if (rawTokens[i + 2].type != TokenType::t_scpeEntr) {
                std::cerr << "Expected '{' after namespace declaration on line: " << rawTokens[i + 1].lineNum
                          << " in file: " << rawTokens[i + 1].fileName << std::endl;
                exit(EXIT_FAILURE);
            }

            i += 3; // skip: namespace <ident> {
            int scopeDepth = 1;

            while (i < rawTokens.size()) {
                if (rawTokens[i].type == TokenType::t_namespace) {
                    std::vector<Token> nestedNamespaceTokens = handleNamespace(rawTokens, namespaceName, i);
                    processedTokens.insert(processedTokens.end(), nestedNamespaceTokens.begin(), nestedNamespaceTokens.end());
                    continue;
                }

                if (rawTokens[i].type == TokenType::t_scpeEntr) {
                    scopeDepth++;
                }
                else if (rawTokens[i].type == TokenType::t_scopeExit) {
                    scopeDepth--;
                    if (scopeDepth == 0) {
                        i++; // consume the namespace closing brace
                        return processedTokens;
                    }
                }

                Token namespacedToken = rawTokens[i];
                namespacedToken._namespace = namespaceName;
                processedTokens.push_back(namespacedToken);
                i++;
            }

            std::cerr << "Expected '}' to close namespace on line: " << rawTokens[i-1].lineNum
                      << " in file: " << rawTokens[i-1].fileName << std::endl;
            exit(EXIT_FAILURE);
        }

        static std::string readFile(const std::string& fileName) {
            std::stringstream contents;
            std::fstream file(fileName);
            if (!file.is_open()) {
                std::cerr << "Error: Could not open file '" << fileName << "'" << std::endl;
                exit(EXIT_FAILURE);
            }
            contents << file.rdbuf();
            return contents.str();
        }

        static std::string stripFiletoRawName(const std::string& fileName) {
            std::string name = fileName;

            const auto lastSlash = name.find_last_of("/\\");
            if (lastSlash != std::string::npos) {
                name = name.substr(lastSlash + 1);
            }

            const auto lastDot = name.find_last_of('.');
            if (lastDot != std::string::npos && lastDot > 0) {
                name = name.substr(0, lastDot);
            }

            return name;
        }

        static std::optional<std::string> findIncludedFile(const std::vector<std::string>& includedFiles, const std::string& name) {
            auto it = std::find_if(includedFiles.cbegin(), includedFiles.cend(), [&](const std::string& includedPath) {
                return includedPath == name || stripFiletoRawName(includedPath) == name;
            });
            if (it == includedFiles.cend()) {
                return std::nullopt;
            }
            return *it;
        }

        const std::string _src;
        const std::string _fileName;
        const std::string _mainFileName;
        std::vector<std::string> _includedFiles;
        size_t _cIndex = 0;
        size_t _lineNum = 1;

};

#endif //OXYGEN_TOKENIZE_H
