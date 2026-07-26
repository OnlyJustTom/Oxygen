#include <iostream>
#include <fstream>
#include <optional>
#include <string>
#include <sstream>
#include <vector>

#include "./Tokenize.hpp"

using namespace std;


static string tokensToAsm(const vector<Token>& tokens) {
    string asmStr = "global _start\n_start:\n";
    for (int i = 0; i < tokens.size(); i++) {
        const Token& token = tokens.at(i);

        if (token.type == TokenType::exit) {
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
    {
        stringstream contents_stream;
        fstream inputFile(argv[1]);
        contents_stream << inputFile.rdbuf();
        contents = contents_stream.str();
    }

    {
        Tokenizer tokenizer(std::move(contents));
        vector<Token> tokens = tokenizer.tokenize();
        string asmStr = tokensToAsm(tokens);
        fstream outputFile("../out.asm", ios::out);
        outputFile << asmStr;
    }

    return EXIT_SUCCESS;
}


