#include <iostream>
#include <fstream>
#include <sstream>

int main(int argc, char* argv[]) {

    if (argc < 3) {
        std::cout << "Usage: syn run file.syn\n";
        return 1;
    }

    std::string command = argv[1];
    std::string file = argv[2];

    if (command == "run") {

        std::ifstream input(file);
        std::stringstream buffer;

        buffer << input.rdbuf();

        std::string source = buffer.str();

        std::cout << source << std::endl;
    }

}