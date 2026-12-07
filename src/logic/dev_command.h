#pragma once
// Parser for the USB-serial dev command line (see
// docs/superpowers/specs/2026-12-07-dev-api-v2-design.md). Pure logic:
// host-testable.
//
//   !render error-image battery=5 msg="HTTP 404" panel=0
//    ^name  ^positional  ^params (k=v; a "quoted" value may hold spaces)
//
// Only lines whose first non-blank character is '!' are commands, so
// stray keystrokes or tools probing the port can't trigger anything.
#include <cctype>
#include <string>
#include <utility>
#include <vector>

struct DevCommand {
    std::string name;                                        // lower-cased
    std::vector<std::string> positional;
    std::vector<std::pair<std::string, std::string>> params; // in order
};

inline bool parseDevCommand(const std::string &line, DevCommand &out) {
    out = DevCommand{};
    size_t i = 0, n = line.size();
    auto skipSpace = [&]() {
        while (i < n && isspace((unsigned char)line[i])) i++;
    };
    skipSpace();
    if (i >= n || line[i] != '!') return false;
    i++;

    std::vector<std::string> tokens;
    while (true) {
        skipSpace();
        if (i >= n) break;
        std::string tok;
        while (i < n && !isspace((unsigned char)line[i])) {
            if (line[i] == '"') { // quoted run: copy verbatim up to the closing quote
                i++;
                while (i < n && line[i] != '"') tok += line[i++];
                if (i < n) i++; // closing quote
            } else {
                tok += line[i++];
            }
        }
        tokens.push_back(tok);
    }
    if (tokens.empty()) return false;

    for (char c : tokens[0]) out.name += (char)tolower((unsigned char)c);
    for (size_t t = 1; t < tokens.size(); t++) {
        size_t eq = tokens[t].find('=');
        if (eq != std::string::npos && eq > 0)
            out.params.emplace_back(tokens[t].substr(0, eq), tokens[t].substr(eq + 1));
        else
            out.positional.push_back(tokens[t]);
    }
    return true;
}
