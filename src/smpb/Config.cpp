#include <smpb/Config.h>

// Core class
#include <smpb/Core.h>

// Log
#include <smpb/Log.h>

#include <charconv>

Config::Config(int argc, char *argv[]) : BaseComponent("Config") {
    // Constructor
    out::log(out::info, componentPrefix, "Args:");
    for (int i = 0; i < argc; i++){
        out::log(out::info, componentPrefix, "  ", i, ": ", argv[i]);
    }
}

int Config::init() {
    if (Core_isDebugModeEnabled()) {
        out::log(out::trace, componentPrefix, "Test LOG");
        out::log(out::debug, componentPrefix, "Test LOG");
        out::log(out::info, componentPrefix, "Test LOG");
        out::log(out::warning, componentPrefix, "Test LOG");
        out::log(out::error, componentPrefix, "Test LOG");
        out::log(out::fatal, componentPrefix, "Test LOG");
    }
    auto config = readFile("files/core.config");

    switch (config.second) {
        case 0:
            break;
        case -ENOENT:
            out::log(out::fatal, componentPrefix, "File core.config not found!");
            return config.second;
            break;
        default:
            out::log(out::fatal, componentPrefix, "readFile(\"files/core.config\") return error code ", config.second);
            return config.second;
            break;
    }

    std::vector<std::pair<std::string, std::string>> commands;
    std::string command[2] = {"", ""};
    std::string s;
    uint32_t p = 0;

    config.first.push_back('\n');

    for (char& ch: config.first) {
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            if (p < 2) command[p] = s;
            if (!s.empty()) p++;
            s = "";
        }
        else {
            s += ch;
        }
        
        if (ch == '\n') {
            if (!command[0].empty() && !command[1].empty()) commands.push_back({command[0], command[1]});
            s = ""; p = 0; command[0] = ""; command[1] = "";
        }
    }

    for (auto& command: commands) {
        if (command.first == "SET_TPS") {
            uint32_t tps = 0;
            const auto& s = command.second;

            auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), tps);

            if (ec != std::errc{} || ptr != s.data() + s.size() || Core_setTPS(tps) != 0) {
                out::log(out::error, componentPrefix, command.first, " ", command.second, " - ", "no valid value!");
            } else {
                out::log(out::info, componentPrefix, command.first, " ", command.second, " - ", "executed!");
            }
        } else {
            out::log(out::error, componentPrefix, command.first, " ", command.second, " - ", "unknown command!");
        }
    }
    return 0;
}