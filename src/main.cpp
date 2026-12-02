#include <string_view>
#include <vector>

#include <Ogma/Parser.hpp>

#include <CrExtractor/App.hpp>
#include <Ganesha/_base.hpp>

int main(int argc, char** argv) {
    std::vector<std::string_view> args{ argv + 1, argv + argc };
    return Ogma::ParseAndExecute<CrExtractor::App>(args);
}
