#pragma once

#include <iostream>
#include <string_view>
#include <utility>

namespace out {
    inline constexpr std::string_view ansi_red   = "\033[31m";
    inline constexpr std::string_view ansi_reset = "\033[0m";
    inline constexpr std::string_view rln        = "\033[0m\n";

    inline constexpr std::string_view trace   = "\033[2m[TRACE] ";
    inline constexpr std::string_view debug   = "\033[32m[DEBUG] ";
    inline constexpr std::string_view info    = "[INFO] ";
    inline constexpr std::string_view warning = "\033[33m[WARN] ";
    inline constexpr std::string_view error   = "\033[31m[ERROR] ";
    inline constexpr std::string_view fatal   = "\033[2;31m[FATAL] ";

    template <typename... Args>
    void log(std::string_view level, Args&&... args) {
        std::cout << level;
        (std::cout << ... << std::forward<Args>(args)) << rln;
    }
}