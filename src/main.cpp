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

    Tokenizer tokenizer(std::move(contents));
    vector<Token> tokens = tokenizer.tokenize();
    Parser parser(tokens);
    std::optional<node::Exit> tree = parser.parse();
    if (!tree.has_value()) {
        std::cerr << "No exit statement found" << std::endl;
        exit(EXIT_FAILURE);
    }
    CodeGen codeGen(std::move(tree.value()));
    {
        string asmStr = codeGen.codeGen();
        fstream outputFile("../out.asm", ios::out);
        outputFile << asmStr;
    }

    system("nasm -f elf64 ../out.asm");
    system("ld -o ../out ../out.o");

    return EXIT_SUCCESS;
}


