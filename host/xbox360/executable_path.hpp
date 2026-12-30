#pragma once
#include <string>
namespace jet2::xbox360 {
// La linea di comando sulla console contiene il nome XEX, spesso tra virgolette.
inline std::string executable_path(const char* line) {
    std::string filename;
    if (line) {
        while (*line == ' ') ++line;
        const bool quote = *line == '"';
        if (quote) ++line;
        while (*line && *line != (quote ? '"' : ' ')) filename += *line++;
        const auto sep = filename.find_last_of("\\/:");
        if (sep != std::string::npos) filename.erase(0, sep+1);
        if (filename == "." || filename == "..") filename.clear();
    }
    // game: è la cartella di lancio, indipendente dal current directory.
    return "game:/" + filename;
}
}
