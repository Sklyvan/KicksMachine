#pragma once
// Minimal JSON DOM, strict parser and canonical writer for presets, state and the parameter
// schema (DECISIONS D-062). Off the audio thread only: everything here allocates.
//
// - Parser: RFC 8259 JSON (no comments, no trailing commas), UTF-8 with an optional BOM, \u escapes
//   incl. surrogate pairs, nesting limit 64, no exceptions. Numbers are parsed locale-independently.
// - Writer: deterministic. Objects keep insertion order (callers decide the canonical order),
//   two-space indentation, arrays of scalars on one line, numbers in their shortest round-trip form.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine::json {

class Value {
public:
    enum class Kind { Null, Bool, Number, String, Array, Object };

    Value() = default;
    Value(bool b) : kind_(Kind::Bool), b_(b) {}
    Value(double n) : kind_(Kind::Number), n_(n) {}
    Value(int n) : kind_(Kind::Number), n_(static_cast<double>(n)) {}
    Value(std::string s) : kind_(Kind::String), s_(std::move(s)) {}
    Value(const char* s) : kind_(Kind::String), s_(s) {}

    static Value array() { return Value(Kind::Array); }
    static Value object() { return Value(Kind::Object); }
    /// A number written as the shortest decimal that round-trips to `f` as a float.
    static Value fromFloat(float f);

    [[nodiscard]] Kind kind() const noexcept { return kind_; }
    [[nodiscard]] bool isNull() const noexcept { return kind_ == Kind::Null; }
    [[nodiscard]] bool isBool() const noexcept { return kind_ == Kind::Bool; }
    [[nodiscard]] bool isNumber() const noexcept { return kind_ == Kind::Number; }
    [[nodiscard]] bool isString() const noexcept { return kind_ == Kind::String; }
    [[nodiscard]] bool isArray() const noexcept { return kind_ == Kind::Array; }
    [[nodiscard]] bool isObject() const noexcept { return kind_ == Kind::Object; }

    [[nodiscard]] bool asBool() const noexcept { return b_; }
    [[nodiscard]] double asNumber() const noexcept { return n_; }
    [[nodiscard]] const std::string& asString() const noexcept { return s_; }

    // Arrays.
    [[nodiscard]] std::size_t size() const noexcept { return kind_ == Kind::Object ? keys_.size() : items_.size(); }
    [[nodiscard]] const Value& at(std::size_t i) const noexcept { return items_[i]; }
    void push(Value v);

    // Objects (insertion order kept; duplicate keys: the last one wins on lookup).
    [[nodiscard]] const std::string& keyAt(std::size_t i) const noexcept { return keys_[i]; }
    [[nodiscard]] const Value& valueAt(std::size_t i) const noexcept { return items_[i]; }
    [[nodiscard]] Value& valueAt(std::size_t i) noexcept { return items_[i]; }
    [[nodiscard]] const Value* get(std::string_view key) const noexcept;
    /// Appends, or replaces the value of an existing key.
    Value& set(std::string key, Value v);
    /// Appends without looking for the key: the caller knows that the object does not hold it.
    Value& append(std::string key, Value v);

private:
    explicit Value(Kind k) : kind_(k) {}

    Kind kind_ = Kind::Null;
    bool b_ = false;
    double n_ = 0.0;
    std::string s_;
    std::vector<std::string> keys_; // Object
    std::vector<Value> items_;      // Array elements or Object values
};

inline constexpr std::size_t kMaxDuplicateReports = 32;

struct ParseResult {
    bool ok = false;
    std::string error;      ///< empty when ok
    std::size_t offset = 0; ///< byte offset of the error
    /// Paths of the keys that stand more than once in their object ("params.tail.level",
    /// "macros[0].name"), once each, at most kMaxDuplicateReports; long keys are cut. Empty when not ok.
    std::vector<std::string> duplicateKeys;
    bool moreDuplicateKeys = false; ///< there are more than the list holds
};

struct ParseOptions {
    /// Refuse an object that holds a key twice (strict files: golden tolerances, render batch lists).
    /// Off by default: presets stay tolerant, the last value counts and ParseResult names the key (D-486).
    bool rejectDuplicateKeys = false;
};

/// Parses `text` into `out`. On failure `out` is left null.
ParseResult parse(std::string_view text, Value& out);
ParseResult parse(std::string_view text, Value& out, const ParseOptions& options);

/// Canonical text with a trailing newline.
std::string write(const Value& v);

/// Shortest decimal text that parses back to exactly `d` (locale independent). "-0" becomes "0".
std::string formatNumber(double d);
/// Shortest decimal text that parses back to exactly `f` as a float.
std::string formatFloat(float f);

} // namespace km::engine::json
