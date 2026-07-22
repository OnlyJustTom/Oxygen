#include <iostream>
#include <fstream>
#include <optional>
#include <string>
#include <sstream>
#include <vector>

using namespace std;

enum class TokenType {
    _return,
    int_lit,
    semi
};


struct Token {
    TokenType type;
    optional<string> value {};
};

vector<Token> tokenize(const string& str) {
    vector<Token> tokens;

    string buf;
    for (int i = 0; i < str.length(); i++) {
        char c = str.at(i);
        if (isalpha(c)) {
            buf.push_back(c);
            i++;
            while (isalnum(str.at(i))) {
                buf.push_back(str.at(i));

                i++;
            }
            i--;

            if (buf == "return") {
                tokens.push_back(Token{TokenType::_return, nullopt});
                buf.clear();
            }
            else {
                cerr << "You messed up!" << endl;
                exit(EXIT_FAILURE);
            }
        }
        else if (isspace(c)) {
            continue;
        }
        else if (isdigit(c)) {
            buf.push_back(c);
            i++;
            while (isdigit(str.at(i))) {
                buf.push_back(str.at(i));
                i++;
            }
            i--;
            tokens.push_back(Token{TokenType::int_lit, buf});
            buf.clear();
        }
        else if (c == ';') {
            tokens.push_back(Token{TokenType::semi, nullopt});
        }
        else {
            cerr << "You messed up!" << endl;
            exit(EXIT_FAILURE);
        }
    }
    return tokens;
}

string tokensToAsm(const vector<Token>& tokens) {
    string asmStr = "global _start\n_start:\n";
    for (int i = 0; i < tokens.size(); i++) {
        const Token& token = tokens.at(i);

        if (token.type == TokenType::_return) {
            //Return with a value "return x;" -> return x
            if (i + 1 < tokens.size() && (tokens.at(i + 1).type == TokenType::int_lit)) {
                if (i + 2 < tokens.size() && tokens.at(i + 2).type == TokenType::semi) {}
                asmStr += "     mov rax, 60\n     mov rdi, " + tokens.at(i + 1).value.value() + "\n";
            }

            //Return with no value "return;" -> return 0
            if (i + 1 < tokens.size() && (tokens.at(i + 1).type == TokenType::semi)) {
                asmStr += "     mov rax, 60\n     mov rdi, 0\n";
            }
            asmStr += "     syscall";
        }
    }
    return asmStr;
}

int main (int argc, char* argv[]) {
    /* arv 1 = input file
     * argv 2 = output file
     * possible flags as well before inputs
    */

    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " <filename.oxy>" << endl;
        return EXIT_FAILURE;
    }

    //Read contents of file to contents_stream string
    string contents;
    stringstream contents_stream;
    {
        fstream inputFile(argv[1]);
        contents_stream << inputFile.rdbuf();
        contents = contents_stream.str();
    }

    vector<Token> tokens = tokenize(contents);
    string asmStr = tokensToAsm(tokens);

    {
        fstream outputFile("../out.asm", ios::out);
        outputFile << asmStr;
    }

    return EXIT_SUCCESS;
}


