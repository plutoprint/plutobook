/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "commandline.h"
#include "plutobook.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace plutobook;

bool equalsIgnoreCase(const std::string& a, const std::string& b)
{
    auto lower = [](unsigned char cc) { return std::tolower(cc); };
    return std::ranges::equal(a, b, {}, lower, lower);
}

template<typename T>
static bool parseInteger(const std::string& text, T& value)
{
    const auto end = text.data() + text.length();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc() && result.ptr == end;
}

bool ValueType<std::string>::parse(const std::string& text, std::string& value)
{
    value = text;
    return true;
}

bool ValueType<int>::parse(const std::string& text, int& value)
{
    return parseInteger(text, value);
}

bool ValueType<uint32_t>::parse(const std::string& text, uint32_t& value)
{
    return parseInteger(text, value) && value > 0;
}

bool ValueType<Length>::parse(const std::string& text, Length& value)
{
    static const Choices<float> table = {
        {"pt", units::pt},
        {"pc", units::pc},
        {"in", units::in},
        {"cm", units::cm},
        {"mm", units::mm},
        {"px", units::px}
    };

    char* unit = nullptr;
    const auto number = std::strtof(text.data(), &unit);
    if(unit == text.data() || !std::isfinite(number) || number < 0)
        return false;
    for(const auto& [name, points] : table) {
        if(equalsIgnoreCase(name, unit)) {
            value.points = number * points;
            return true;
        }
    }

    return false;
}

CommandLine::CommandLine(std::string program, std::string summary)
    : m_program(std::move(program))
    , m_summary(std::move(summary))
{
}

void CommandLine::addArgument(std::string name, std::string& value, std::string help)
{
    m_arguments.push_back({std::move(name), value, std::move(help)});
}

void CommandLine::parse(int argc, char* argv[]) const
{
    size_t argumentCount = 0;
    bool acceptsOptions = true;
    for(int i = 1; i < argc; ++i) {
        const std::string text(argv[i]);
        if(acceptsOptions && text == "--") {
            acceptsOptions = false;
            continue;
        }

        const auto isOption = acceptsOptions && text.length() > 1 && text.front() == '-';
        if(!isOption) {
            if(argumentCount == m_arguments.size())
                fail("unexpected argument '" + text + "'");
            m_arguments[argumentCount++].value = text;
            continue;
        }

        if(text == "-h" || text == "--help") {
            printHelp();
            std::exit(EXIT_SUCCESS);
        }

        if(text == "-v" || text == "--version") {
            std::printf("%s %s\n", m_program.data(), PLUTOBOOK_VERSION_STRING);
            std::exit(EXIT_SUCCESS);
        }

        if(text == "-i" || text == "--info") {
            std::printf("%s", plutobook_build_info());
            std::exit(EXIT_SUCCESS);
        }

        const auto equals = text.find('=');
        if(equals != std::string::npos) {
            parseOption(text.substr(0, equals), text.substr(equals + 1));
        } else if(findOption(text) && i + 1 == argc) {
            fail("option " + text + " needs a value");
        } else {
            parseOption(text, i + 1 < argc ? argv[++i] : "");
        }
    }

    if(argumentCount < m_arguments.size()) {
        fail("missing argument <" + m_arguments[argumentCount].name + ">");
    }
}

void CommandLine::parseOption(const std::string& name, const std::string& value) const
{
    const auto option = findOption(name);
    if(option == nullptr)
        fail("unknown option '" + name + "'");
    if(!option->parse(value)) {
        fail("invalid value '" + value + "' for " + name + ", expected " + option->expected);
    }
}

const CommandLine::Option* CommandLine::findOption(const std::string& name) const
{
    for(const auto& option : m_options) {
        if(option.name == name) {
            return &option;
        }
    }

    return nullptr;
}

void CommandLine::printHelp() const
{
    std::vector<std::pair<std::string, std::string>> arguments;
    std::vector<std::pair<std::string, std::string>> options;

    std::string usage = m_program + " [options]";
    for(const auto& argument : m_arguments) {
        usage += " <" + argument.name + ">";
        arguments.emplace_back("<" + argument.name + ">", argument.help);
    }

    for(const auto& option : m_options)
        options.emplace_back(option.name + " " + option.hint, option.help);
    options.emplace_back("-h, --help", "Show this help");
    options.emplace_back("-v, --version", "Show the version");
    options.emplace_back("-i, --info", "Show how PlutoBook was built");

    size_t width = 0;
    for(const auto& [name, help] : options) {
        if(name.length() > width) {
            width = name.length();
        }
    }

    auto printRows = [width](const auto& rows) {
        for(const auto& [name, help] : rows) {
            std::printf("  %-*s  %s\n", static_cast<int>(width), name.data(), help.data());
        }
    };

    std::printf("%s\n\nUsage: %s\n\nArguments:\n", m_summary.data(), usage.data());
    printRows(arguments);
    std::printf("\nOptions:\n");
    printRows(options);
}

void CommandLine::fail(const std::string& message) const
{
    std::fprintf(stderr, "%s: error: %s\nTry '%s --help' for more information.\n", m_program.data(), message.data(), m_program.data());
    std::exit(2);
}
