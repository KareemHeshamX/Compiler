#include "compiler/utils/FileUtils.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace compiler::utils {

std::string readFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Failed to open file: " + path);
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}  // namespace compiler::utils
