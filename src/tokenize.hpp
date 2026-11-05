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
    t_bool_lit,
    t_typeName,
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
    t_amp,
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
    t_using,
    t_colon,
    t_equiv,
    t_comma,
    t_func,
    t_return,
    t_globalConst,
    t_const,
    t_struct,
};


inline std::optional<int> binaryPrecedence(TokenType type) {
    switch (type) {
        case TokenType::t_equiv:
            return 0;
        case TokenType::t_plus:
            return 1;
        case TokenType::t_minus:
            return 1;
        case TokenType::t_mult:
            return 2;
        case TokenType::t_div:
            return 2;
        // case TokenType::t_mod:
        //     return 3;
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
    bool isGlobal = false;
    bool isConst = false;
};


class Tokenizer {
    public:
    explicit inline Tokenizer(std::string src, std::string fileName, std::string mainFileName)
        : _src(std::move(src))
        , _fileName(std::move(fileName))
    , _mainFileName(std::move(mainFileName)) {
     }

    // sharedNamespaces threads the set of already-claimed namespace names through
    // recursive include tokenisation so that no two namespaces (declared namespaces
    // or files, which are themselves namespaces) can share the same name.
    inline std::vector<Token> tokenize(std::vector<std::string>* sharedNamespaces = nullptr, std::vector<std::string>* sharedIncludedPaths = nullptr) {
         std::string buf;
         std::vector<Token> rawTokens;
        _lineNum = 1;
        std::vector<std::string> localNamespaces;
        std::vector<std::string>& claimedNamespaces = (sharedNamespaces != nullptr) ? *sharedNamespaces : localNamespaces;
        const bool isRootTokenizer = (sharedNamespaces == nullptr);
        // Tracks every "include <path>" already spliced in anywhere in the include
        // tree, so a diamond include (two files both including a shared header) is a
        // no-op on the repeat visit instead of re-claiming (and colliding on) the
        // header's namespace name.
        std::vector<std::string> localIncludedPaths;
        std::vector<std::string>& includedPaths = (sharedIncludedPaths != nullptr) ? *sharedIncludedPaths : localIncludedPaths;
         while (peekChar().has_value()) {
             if (std::isalpha(peekChar().value())) {
                 buf.push_back(consumeChar());
                 while (peekChar().has_value() && std::isalnum(peekChar().value()) || peekChar().value() == '_') {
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
                     continue;
                 }
                 if (buf == "using") {
                    buf.clear();
                    rawTokens.push_back(Token{.type = TokenType::t_using, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                    continue;
                 }
                 if (buf == "true") {
                     rawTokens.push_back(Token{.type = TokenType::t_bool_lit, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "false") {
                        rawTokens.push_back(Token{.type = TokenType::t_bool_lit, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                        buf.clear();
                        continue;
                 }
                 if (buf == "int" || buf == "float" || buf == "char" || buf == "bool" || buf =="int64" || buf == "int32" || buf == "int16" || buf == "int8" || buf == "uint64" || buf == "uint32" || buf == "uint16" || buf == "uint8") {
                     rawTokens.push_back(Token{.type = TokenType::t_typeName, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "func") {
                     rawTokens.push_back(Token{.type = TokenType::t_func, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "return") {
                     rawTokens.push_back(Token{.type = TokenType::t_return, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
                 if (buf == "global") {
                        rawTokens.push_back(Token{.type = TokenType::t_globalConst, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName, .isGlobal = true});
                        buf.clear();
                        continue;
                 }
                 if (buf == "const") {
                        rawTokens.push_back(Token{.type = TokenType::t_globalConst, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName, .isConst = true});
                        buf.clear();
                        continue;
                 }
                 if (buf == "struct") {
                        rawTokens.push_back(Token{.type = TokenType::t_struct, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                        buf.clear();
                        continue;
                 }
                 else {
                     rawTokens.push_back(Token{.type = TokenType::t_ident, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     buf.clear();
                     continue;
                 }
             }
             else if (std::isdigit(peekChar().value()) || (peekChar().value() == '.' && peekChar(1).has_value() && std::isdigit(peekChar(1).value()))) {
                 bool isFloat = false;
                 buf.push_back(consumeChar());
                 while (peekChar().has_value()) {
                     if (std::isdigit(peekChar().value())) {
                         buf.push_back(consumeChar());
                     }
                     else if (peekChar().value() == '.') {
                         isFloat = true;
                         buf.push_back(consumeChar());
                     }
                     else {
                         break;
                     }
                 }
                 if (isFloat) {
                     rawTokens.push_back(Token{.type = TokenType::t_float_lit, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 }
                 else {
                    rawTokens.push_back(Token{.type = TokenType::t_int_lit, .value = buf, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 }
                 buf.clear();
             }
             else if (peekChar().value() == '\'') {
                 consumeChar(); // opening '
                 if (!peekChar().has_value()) {
                     std::cerr << "Unterminated character literal on line: " << _lineNum << " in file: " << _fileName << std::endl;
                     exit(EXIT_FAILURE);
                 }
                 char decoded;
                 if (peekChar().value() == '\\') {
                     consumeChar(); // the backslash
                     if (!peekChar().has_value()) {
                         std::cerr << "Unterminated escape sequence in character literal on line: " << _lineNum << " in file: " << _fileName << std::endl;
                         exit(EXIT_FAILURE);
                     }
                     const char esc = consumeChar();
                     switch (esc) {
                         case 'n':  decoded = '\n'; break;
                         case 't':  decoded = '\t'; break;
                         case 'r':  decoded = '\r'; break;
                         case '0':  decoded = '\0'; break;
                         case '\\': decoded = '\\'; break;
                         case '\'': decoded = '\''; break;
                         case '"':  decoded = '"';  break;
                         default:
                             std::cerr << "Unknown escape sequence '\\" << esc << "' in character literal on line: " << _lineNum << " in file: " << _fileName << std::endl;
                             exit(EXIT_FAILURE);
                     }
                 }
                 else if (peekChar().value() == '\'') {
                     std::cerr << "Empty character literal on line: " << _lineNum << " in file: " << _fileName << std::endl;
                     exit(EXIT_FAILURE);
                 }
                 else {
                     decoded = consumeChar();
                 }
                 if (!peekChar().has_value() || peekChar().value() != '\'') {
                     std::cerr << "Expected ' to close character literal on line: " << _lineNum << " in file: " << _fileName << std::endl;
                     exit(EXIT_FAILURE);
                 }
                 consumeChar(); // closing '
                 // Store the decoded byte value so code gen can treat it like an int literal.
                 rawTokens.push_back(Token{.type = TokenType::t_char_lit, .value = std::to_string(static_cast<unsigned char>(decoded)), .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 continue;
             }
             else if (peekChar().value() == ',') {
                 rawTokens.push_back(Token{.type = TokenType::t_comma, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 consumeChar();
                 continue;
             }
             else if (peekChar().value() == '(') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::t_openParen, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 continue;
             }
             else if (peekChar().value() == ')') {
                 consumeChar();
                 rawTokens.push_back(Token{.type = TokenType::t_closeParen, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                 continue;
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
                    else{
                        rawTokens.push_back(Token{.type = TokenType::t_colon, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                        consumeChar(); // Consume single ':'
                        continue;
                    }
             }
             else if (peekChar().value() == '=') {
                 if (peekChar(1).has_value() && peekChar(1).value() == '=') {
                     rawTokens.push_back(Token{.type = TokenType::t_equiv, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
                     consumeChar(); // Consume first '='
                     consumeChar(); // Consume second '='
                     continue;
                 }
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
             else if (peekChar().value() == '&') {
                 rawTokens.push_back(Token{.type = TokenType::t_amp, .lineNum = static_cast<int>(_lineNum), .fileName = _fileName});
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

        // A file is its own namespace, so the main file's name is the first claimed
        // namespace. Included files claim their name just before they are tokenised.
        if (isRootTokenizer) {
            claimNamespaceName(claimedNamespaces, stripFiletoRawName(_mainFileName), "File", -1, _mainFileName);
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
                    const bool alreadyIncluded = std::find(includedPaths.cbegin(), includedPaths.cend(), pathToFile) != includedPaths.cend();
                    if (!alreadyIncluded) {
                        includedPaths.push_back(pathToFile);
                        claimNamespaceName(claimedNamespaces, stripFiletoRawName(pathToFile), "Included file",
                                           rawTokens[i].lineNum, rawTokens[i].fileName);
                        Tokenizer tokenizer(readFile(pathToFile), rawTokens[i].value.value(), _mainFileName);
                        std::vector<Token> includedTokens = tokenizer.tokenize(&claimedNamespaces, &includedPaths);
                        processedTokens.insert(processedTokens.end(), includedTokens.begin(), includedTokens.end());
                    }
                    // else: this exact file was already included elsewhere in the tree;
                    // skip re-splicing its tokens (acts like a header guard).
                } else {
                    std::cerr << "Missing or wrong file path" << std::endl;
                    exit(EXIT_FAILURE);
                }
            }
            else if (rawTokens[i].type == TokenType::t_using && i + 1 < rawTokens.size() && rawTokens[i + 1].type == TokenType::t_namespace) {
                i = i + 2; //Skip the "using" and "namespace" tokens
                rejectSelfReferentialUsing(stripFiletoRawName(rawTokens[i].fileName), rawTokens[i]);
                if (rawTokens[i].value.has_value()) {
                    std::vector<Token> usingNamespaceTokens = handleUsingNamespace(rawTokens, stripFiletoRawName(rawTokens[i].value.value()), i, claimedNamespaces);
                    processedTokens.insert(processedTokens.end(), usingNamespaceTokens.begin(), usingNamespaceTokens.end());
                    i--;

                }else {
                    std::cerr << "Expected namespace identifier after 'using namespace' on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                }

            }
            else if (rawTokens[i].type == TokenType::t_namespace) {

                std::vector<Token> namespaceTokens = handleNamespace(rawTokens, stripFiletoRawName(rawTokens[i].fileName), i, claimedNamespaces);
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

    // claimedNamespaces holds every namespace path already in use. Files claim their
    // bare name (e.g. "vars"); declared namespaces claim their fully-qualified path
    // (e.g. "vars/ns1/ns2"). Qualifying the path means the same leaf name may be
    // reused under different parents (ns1::ns2 and ns3::ns2, or a file "test" and a
    // nested namespace "vars/test") while still rejecting a genuine duplicate: a
    // second declaration at the exact same path.
    static void claimNamespaceName(std::vector<std::string>& claimedNamespaces, const std::string& qualifiedName, const std::string& kind, int lineNum, const std::string& fileName) {
        const bool pathTaken = std::find(claimedNamespaces.cbegin(), claimedNamespaces.cend(), qualifiedName) != claimedNamespaces.cend();
        if (pathTaken) {
            std::cerr << kind << " '" << qualifiedName << "' cannot share its name with another namespace";
            if (lineNum >= 0) {
                std::cerr << " on line: " << lineNum << " in file: " << fileName;
            }
            std::cerr << std::endl;
            exit(EXIT_FAILURE);
        }
        claimedNamespaces.push_back(qualifiedName);
    }

    static bool doesNamespaceExist(const std::vector<std::string>& claimedNamespaces, const std::string& qualifiedName) {
        return std::find(claimedNamespaces.cbegin(), claimedNamespaces.cend(), qualifiedName) != claimedNamespaces.cend();
    }

    // The trailing segment of a qualified namespace path ("vars/test/test2" -> "test2").
    static std::string namespaceLeaf(const std::string& qualifiedName) {
        const auto lastSlash = qualifiedName.find_last_of('/');
        return lastSlash == std::string::npos ? qualifiedName : qualifiedName.substr(lastSlash + 1);
    }

    // Rejects "using namespace X" written directly inside namespace X. Resolution is
    // relative to the enclosing namespace, so this would look for a child X/X rather
    // than re-opening the current scope, which is never what the author means.
    static void rejectSelfReferentialUsing(const std::string& enclosingNamespace, const Token& namespaceToken) {
        if (namespaceToken.value.has_value() && namespaceLeaf(enclosingNamespace) == namespaceToken.value.value()) {
            std::cerr << "Cannot use namespace '" << namespaceToken.value.value()
                      << "' from within itself on line: " << namespaceToken.lineNum
                      << " in file: " << namespaceToken.fileName << std::endl;
            exit(EXIT_FAILURE);
        }
    }

    static std::vector<Token> handleUsingNamespace(const std::vector<Token>& rawTokens, const std::string& parentNamespace, size_t& i, std::vector<std::string>& claimedNamespaces) {
            std::vector<Token> processedTokens = {};
            std::string namespaceName = parentNamespace;
            if (rawTokens[i+1].type == TokenType::t_namespaceExplr && rawTokens[i+2].type == TokenType::t_ident && rawTokens[i+2].value.has_value()) {
                i = i+2;
                namespaceName += "/" + rawTokens[i].value.value();
                processedTokens = handleUsingNamespace(rawTokens, namespaceName, i, claimedNamespaces);
                return processedTokens; //Final return after all recursion
            }
            else {
                //nsname = vars/ns1
                if (!doesNamespaceExist(claimedNamespaces, namespaceName)) {
                    std::cerr << "Using namespace '" << namespaceName << "' which has not been declared on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
                if (rawTokens[i+1].type != TokenType::t_scpeEntr) {
                    std::cerr << "Expected '{' after using namespace declaration on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                    exit(EXIT_FAILURE);
                }
                i = i + 2; //Skip the '{' token
                int scopeDepth = 1;

                while (i < rawTokens.size()) {
                    if (rawTokens[i].type == TokenType::t_namespace) {
                        // handleNamespace appends the declared leaf name itself, so pass the
                        // running namespace unchanged rather than mutating it for later siblings.
                        std::vector<Token> nestedNamespaceTokens = handleNamespace(rawTokens, namespaceName, i, claimedNamespaces);
                        processedTokens.insert(processedTokens.end(), nestedNamespaceTokens.begin(), nestedNamespaceTokens.end());
                        continue;
                    }

                    if (rawTokens[i].type == TokenType::t_scpeEntr) {
                        scopeDepth++;
                    }
                    if (rawTokens[i].type == TokenType::t_using && i + 1 < rawTokens.size() && rawTokens[i + 1].type == TokenType::t_namespace) {
                        i = i + 2; // Skip the 'using' and 'namespace' tokens
                        if (rawTokens[i].value.has_value()) {
                            rejectSelfReferentialUsing(namespaceName, rawTokens[i]);
                            const std::string nestedNamespaceName = namespaceName + "/" + rawTokens[i].value.value();
                            std::vector<Token> nestedUsingNamespaceTokens = handleUsingNamespace(rawTokens, nestedNamespaceName, i, claimedNamespaces);
                            processedTokens.insert(processedTokens.end(), nestedUsingNamespaceTokens.begin(), nestedUsingNamespaceTokens.end());
                            // handleUsingNamespace consumes its own closing '}', leaving i on
                            // the next token, so no adjustment is needed here.
                            continue;
                        }
                        else {
                            std::cerr << "Expected namespace identifier after 'using namespace' on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                            exit(EXIT_FAILURE);
                        }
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

            return processedTokens;
        }


    static std::vector<Token> handleNamespace(const std::vector<Token>& rawTokens, const std::string& parentNamespace, size_t& i, std::vector<std::string>& claimedNamespaces) {
            std::vector<Token> processedTokens = {};
            std::string namespaceName = {};
            if (i + 2 >= rawTokens.size() || !rawTokens[i + 1].value.has_value() || rawTokens[i + 1].type != TokenType::t_ident) {
                std::cerr << "Expected namespace identifier on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                exit(EXIT_FAILURE);
            }
            namespaceName = parentNamespace + "/" + rawTokens[i + 1].value.value(); //Calculated namespace name - i + 1 is ident of namespace name

            claimNamespaceName(claimedNamespaces, namespaceName, "Namespace", rawTokens[i + 1].lineNum, rawTokens[i + 1].fileName);
            if (rawTokens[i + 2].type != TokenType::t_scpeEntr) {
                std::cerr << "Expected '{' after namespace declaration on line: " << rawTokens[i + 1].lineNum
                          << " in file: " << rawTokens[i + 1].fileName << std::endl;
                exit(EXIT_FAILURE);
            }

            i += 3; // skip: namespace <ident> {

            int scopeDepth = 1;

            while (i < rawTokens.size()) {
                if (rawTokens[i].type == TokenType::t_namespace) {
                    std::vector<Token> nestedNamespaceTokens = handleNamespace(rawTokens, namespaceName, i, claimedNamespaces);
                    processedTokens.insert(processedTokens.end(), nestedNamespaceTokens.begin(), nestedNamespaceTokens.end());
                    continue;
                }

                if (rawTokens[i].type == TokenType::t_scpeEntr) {
                    scopeDepth++;
                }
                if (rawTokens[i].type == TokenType::t_using && i + 1 < rawTokens.size() && rawTokens[i + 1].type == TokenType::t_namespace) {
                    i = i + 2; // Skip the 'using' and 'namespace' tokens
                    if (rawTokens[i].value.has_value()) {
                        rejectSelfReferentialUsing(namespaceName, rawTokens[i]);
                        const std::string nestedNamespaceName = namespaceName + "/" + rawTokens[i].value.value();
                        std::vector<Token> nestedUsingNamespaceTokens = handleUsingNamespace(rawTokens, nestedNamespaceName, i, claimedNamespaces);
                        processedTokens.insert(processedTokens.end(), nestedUsingNamespaceTokens.begin(), nestedUsingNamespaceTokens.end());
                        // handleUsingNamespace consumes its own closing '}', leaving i on
                        // the next token, so no adjustment is needed here.
                        continue;
                    }
                    else {
                        std::cerr << "Expected namespace identifier after 'using namespace' on line: " << rawTokens[i].lineNum << " in file: " << rawTokens[i].fileName << std::endl;
                        exit(EXIT_FAILURE);
                    }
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