/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#ifndef PLUTOBOOK_COMMANDLINE_H
#define PLUTOBOOK_COMMANDLINE_H

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

bool equalsIgnoreCase(const std::string& a, const std::string& b);

struct Length {
    float points;
};

template<typename T>
struct ValueType;

template<>
struct ValueType<std::string> {
    static constexpr auto hint = "<text>";
    static constexpr auto expected = "some text";
    static bool parse(const std::string& text, std::string& value);
};

template<>
struct ValueType<int> {
    static constexpr auto hint = "<number>";
    static constexpr auto expected = "a whole number";
    static bool parse(const std::string& text, int& value);
};

template<>
struct ValueType<uint32_t> {
    static constexpr auto hint = "<number>";
    static constexpr auto expected = "a positive whole number";
    static bool parse(const std::string& text, uint32_t& value);
};

template<>
struct ValueType<Length> {
    static constexpr auto hint = "<length>";
    static constexpr auto expected = "a length such as 210mm or 8.5in";
    static bool parse(const std::string& text, Length& value);
};

template<typename T>
struct ValueType<std::optional<T>> : ValueType<T> {
    static bool parse(const std::string& text, std::optional<T>& value) { return ValueType<T>::parse(text, value.emplace()); }
};

template<typename T>
using Choices = std::vector<std::pair<std::string, T>>;

class CommandLine {
public:
    CommandLine(std::string program, std::string summary);

    void addArgument(std::string name, std::string& value, std::string help);

    template<typename T>
    void addOption(std::string name, T& value, std::string help);

    template<typename T, typename V>
    void addOption(std::string name, T& value, Choices<V> choices, std::string help);

    void parse(int argc, char* argv[]) const;

private:
    struct Argument {
        std::string name;
        std::string& value;
        std::string help;
    };

    struct Option {
        std::string name;
        std::string hint;
        std::string help;
        std::string expected;
        std::function<bool(const std::string& text)> parse;
    };

    void parseOption(const std::string& name, const std::string& value) const;
    const Option* findOption(const std::string& name) const;

    void printHelp() const;
    void fail(const std::string& message) const;

    std::string m_program;
    std::string m_summary;
    std::vector<Argument> m_arguments;
    std::vector<Option> m_options;
};

template<typename T>
void CommandLine::addOption(std::string name, T& value, std::string help)
{
    using Type = ValueType<T>;
    auto parse = [&value](const std::string& text) { return Type::parse(text, value); };
    m_options.push_back({std::move(name), Type::hint, std::move(help), Type::expected, parse});
}

template<typename T, typename V>
void CommandLine::addOption(std::string name, T& value, Choices<V> choices, std::string help)
{
    std::string names;
    for(const auto& [choiceName, choiceValue] : choices) {
        if(!names.empty())
            names += ", ";
        names += choiceName;
    }

    auto parse = [&value, choices = std::move(choices)](const std::string& text) {
        for(const auto& [choiceName, choiceValue] : choices) {
            if(equalsIgnoreCase(choiceName, text)) {
                value = choiceValue;
                return true;
            }
        }

        return false;
    };

    m_options.push_back({std::move(name), "<name>", help + ": " + names, "one of " + names, parse});
}

#endif // PLUTOBOOK_COMMANDLINE_H
