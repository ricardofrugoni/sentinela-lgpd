#include <exception>
#include <iostream>

#include "cli_options.hpp"
#include "commands.hpp"

int main(int argc, char** argv) {
    using namespace sentinela::cli;
    std::ios::sync_with_stdio(false);
    try {
        return run(parse_cli(argc, argv), std::cout, std::cerr);
    } catch (const UsageError& e) {
        std::cerr << "erro: " << e.what() << "\n\n" << usage();
    } catch (const std::exception& e) {
        std::cerr << "erro: " << e.what() << '\n';
    }
    return kExitError;
}
