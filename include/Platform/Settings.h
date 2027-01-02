#ifndef HOMM3_PLATFORM_SETTINGS_H
#define HOMM3_PLATFORM_SETTINGS_H

#include "fixed_ints.h"
#include "Platform/Utf8.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace platform {

// A profile declares each field once. A missing setting and a newly
// generated template both get the default from the same declaration.
class Settings {
public:
    explicit Settings(utf8::View fileName = {});
    ~Settings();

    template<class T>
    class Field {
        friend class Settings;
        using Validator = std::function<bool(const T&)>;
        Settings& owner;
        const char* section;
        const char* name;
        Validator valid;

        Field(Settings& profile, const char* table, const char* key, T value)
            : owner(profile), section(table), name(key), initial(std::move(value)) {}

    public:
        const T initial;

        T get() const
        {
            T value = initial;
            owner.read(section, name, value);
            return value;
        }

        // Report a problem only the consumer can detect, such as a missing language pack.
        void warn(const utf8::Text& reason) const { owner.warn(section, name, reason.bytes()); }

        void set(const T& value)
        {
            owner.write(section, name, valid && !valid(value) ? initial : value);
        }

        // In particular, do not convert integers to switches or vice versa.
        template<class U> void set(const U&) = delete;
    };

    // Filenames are keys chosen by the player. Their values are still typed.
    class NumberTable {
        friend class Settings;
        Settings& owner;
        const char* section;
        bool (*valid)(i32);

        NumberTable(Settings& profile, const char* table, bool (*validator)(i32))
            : owner(profile), section(table), valid(validator) {}

    public:
        std::optional<i32> get(utf8::View name) const;
        void set(utf8::View name, i32 value);
        template<class U> void set(utf8::View, U) = delete;
    };

    std::string toToml() const;

    bool save();

protected:
    using Flag = Field<bool>;
    using Number = Field<i32>;
    using Decimal = Field<float>;
    using Text = Field<utf8::Text>;
    using Strings = Field<std::vector<utf8::Text>>;
    using OptionalNumber = Field<std::optional<i32>>;

    template<class T>
    Field<T> field(const char* section, const char* name, T initial, const char* help = nullptr,
                   typename Field<T>::Validator valid = {})
    {
        static_assert(std::is_same_v<T, bool> || std::is_same_v<T, i32> || std::is_same_v<T, float>
                      || std::is_same_v<T, utf8::Text> || std::is_same_v<T, std::vector<utf8::Text>>,
                      "unsupported settings field type");
        Field<T> option(*this, section, name, std::move(initial));
        option.valid = valid;
        declare(section, name, valid ? help : nullptr);
        // Keep valid TOML values as supplied. Converting them to game text
        // and back can discard part of a string before the user edits it.
        T value = option.initial;
        if (!read(section, name, value))
            option.set(value);
        else if (valid && !valid(value))
            write(section, name, option.initial);
        describe(section, name, help);
        return option;
    }

    template<i32 Min, i32 Max, i32 Initial>
    Number range(const char* section, const char* name)
    {
        static_assert(Min <= Initial && Initial <= Max, "default outside the allowed range");
        const std::string help = std::to_string(Min) + " to " + std::to_string(Max);
        return field<i32>(section, name, Initial, help.c_str(),
                          [](const i32& value) { return value >= Min && value <= Max; });
    }

    // C++17 takes no decimals as template arguments.
    Decimal range(const char* section, const char* name, float min, float max, float initial);

    // An absent value has a meaning of its own. Show a commented example.
    OptionalNumber optionalNumber(const char* section, const char* name, i32 example);
    NumberTable numberTable(const char* section, const char* exampleName, i32 exampleValue,
                            bool (*valid)(i32) = nullptr);

    // The final profile's constructor runs after all inherited and local fields.
    void checkUnknown();

private:
    struct Data;
    std::unique_ptr<Data> data;

    bool isTemplate() const;
    void declare(const char* section, const char* name, const char* bounds = nullptr);
    void warn(const char* section, const char* name, const std::string& reason) const;
    void describe(const char* section, const char* name, const char* help, std::optional<i32> example = {});
    std::optional<i32> number(const char* section, const std::string& name) const;
    // A missing or mistyped field leaves the default in place. For a
    // mixed array keep its string entries and report it as incomplete.
    bool read(const char* section, const char* name, i32& value) const;
    bool read(const char* section, const char* name, float& value) const;
    bool read(const char* section, const char* name, bool& value) const;
    bool read(const char* section, const char* name, utf8::Text& value) const;
    bool read(const char* section, const char* name, std::vector<utf8::Text>& value) const;
    void read(const char* section, const char* name, std::optional<i32>& value) const;
    void write(const char* section, const char* name, i32 value);
    void write(const char* section, const char* name, float value);
    void write(const char* section, const char* name, bool value);
    void write(const char* section, const char* name, const utf8::Text& value);
    void write(const char* section, const char* name, const std::vector<utf8::Text>& values);
    void write(const char* section, const char* name, std::optional<i32> value);
};

}

#endif
