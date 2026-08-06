#include <iostream>
#include <fstream>
#include <optional>
#include <string>
#include <sstream>
#include <vector>

#include "./parser.hpp"
#include "./tokenize.hpp"
#include "./codeGen.hpp"

using namespace std;

std::string readFile(const std::string& fileName) {
    std::stringstream contents;
    std::fstream file(fileName);
    contents << file.rdbuf();
    return contents.str();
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
    string contents = readFile(argv[1]);


    Tokenizer tokenizer(std::move(contents), argv[1]);
    vector<Token> tokens = tokenizer.tokenize();
    Parser parser(tokens);
    std::optional<node::Program> prog = parser.parseProgram();
    if (!prog.has_value()) {
        std::cerr << "Invalid Program" << std::endl;
        exit(EXIT_FAILURE);
    }
    // for (node::Include include : prog->includes) {
    //     Tokenizer includeTokenizer(std::move(readFile(include.ident.value.value())));
    //     std::vector<Token> includeTokens = includeTokenizer.tokenize();
    //     Parser includeParser(includeTokens);
    //     std::optional<node::Program> includeProgram = includeParser.parseProgram();
    //     CodeGen includeCodeGen(std::move(includeProgram.value()));
    //     string asmStr = includeCodeGen.genProg();
    //     fstream outputFile("../out.asm", ios::out);
    //     outputFile << asmStr;
    // }

    CodeGen codeGen(std::move(prog.value()));
    {
        string asmStr = codeGen.genProg();
        fstream outputFile("../out.asm", ios::out);
        outputFile << asmStr;
    }

    system("nasm -f elf64 ../out.asm");
    system("ld -o ../out ../out.o");

    return EXIT_SUCCESS;
}


