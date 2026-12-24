#include "engine/Json.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <utility>

namespace km::engine::json {

namespace {

constexpr int kMaxDepth = 64;
constexpr std::size_t kMaxKeyInPath = 64; ///< bytes of a key in the path of a duplicate

bool parseDoubleClassic(std::string_view text, double& out) {
    std::istringstream is{std::string(text)};
    is.imbue(std::locale::classic());
    double d = 0.0;
    is >> d;
    if (is.fail() || !std::isfinite(d)) return false;
    out = d;
    return true;
}

std::string formatClassic(double d, int precision) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::setprecision(precision) << d;
    return os.str();
}

class Parser {
public:
    Parser(std::string_view text, bool rejectDuplicateKeys) : t_(text), rejectDuplicates_(rejectDuplicateKeys) {
        if (t_.size() >= 3 && static_cast<unsigned char>(t_[0]) == 0xEF && static_cast<unsigned char>(t_[1]) == 0xBB &&
            static_cast<unsigned char>(t_[2]) == 0xBF)
            pos_ = 3;
    }

    ParseResult run(Value& out) {
        skipWs();
        if (!parseValue(out, 0)) return fail();
        skipWs();
        if (pos_ != t_.size()) {
            err_ = "trailing characters after the JSON value";
            return fail();
        }
        ParseResult result;
        result.ok = true;
        result.duplicateKeys = std::move(duplicates_);
        result.moreDuplicateKeys = moreDuplicates_;
        return result;
    }

private:
    ParseResult fail() {
        ParseResult result;
        result.error = err_.empty() ? std::string("invalid JSON") : err_;
        result.offset = pos_;
        return result;
    }

    /// Where the parser is: a key of an object, or without one an index of an array.
    struct Step {
        const std::string* key = nullptr;
        std::size_t index = 0;
    };

    static void appendKey(std::string& path, const std::string& key) {
        std::size_t length = std::min(key.size(), kMaxKeyInPath);
        if (length < key.size())
            while (length > 0 && (static_cast<unsigned char>(key[length]) & 0xC0u) == 0x80u) --length; // whole characters
        if (!path.empty()) path += '.';
        path.append(key, 0, length);
        if (length < key.size()) path += "...";
    }

    void reportDuplicate(const std::string& key) {
        if (duplicates_.size() == kMaxDuplicateReports) {
            moreDuplicates_ = true;
            return;
        }
        std::string path;
        for (const Step& step : path_) {
            if (step.key != nullptr) appendKey(path, *step.key);
            else path += '[' + std::to_string(step.index) + ']';
        }
        appendKey(path, key);
        duplicates_.push_back(std::move(path));
    }

    void skipWs() {
        while (pos_ < t_.size() && (t_[pos_] == ' ' || t_[pos_] == '\t' || t_[pos_] == '\n' || t_[pos_] == '\r'))
            ++pos_;
    }

    bool expect(std::string_view word) {
        if (t_.substr(pos_, word.size()) != word) {
            err_ = "unexpected token";
            return false;
        }
        pos_ += word.size();
        return true;
    }

    bool parseValue(Value& out, int depth) {
        if (depth > kMaxDepth) {
            err_ = "nesting deeper than 64 levels";
            return false;
        }
        if (pos_ >= t_.size()) {
            err_ = "unexpected end of input";
            return false;
        }
        switch (t_[pos_]) {
        case '{': return parseObject(out, depth);
        case '[': return parseArray(out, depth);
        case '"': {
            std::string s;
            if (!parseString(s)) return false;
            out = Value(std::move(s));
            return true;
        }
        case 't':
            if (!expect("true")) return false;
            out = Value(true);
            return true;
        case 'f':
            if (!expect("false")) return false;
            out = Value(false);
            return true;
        case 'n':
            if (!expect("null")) return false;
            out = Value();
            return true;
        default: return parseNumber(out);
        }
    }

    bool parseNumber(Value& out) {
        const std::size_t start = pos_;
        auto digit = [&] { return pos_ < t_.size() && t_[pos_] >= '0' && t_[pos_] <= '9'; };
        if (pos_ < t_.size() && t_[pos_] == '-') ++pos_;
        if (!digit()) {
            err_ = "invalid value";
            return false;
        }
        if (t_[pos_] == '0') {
            ++pos_;
        } else {
            while (digit()) ++pos_;
        }
        if (pos_ < t_.size() && t_[pos_] == '.') {
            ++pos_;
            if (!digit()) {
                err_ = "digit expected after the decimal point";
                return false;
            }
            while (digit()) ++pos_;
        }
        if (pos_ < t_.size() && (t_[pos_] == 'e' || t_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < t_.size() && (t_[pos_] == '+' || t_[pos_] == '-')) ++pos_;
            if (!digit()) {
                err_ = "digit expected in the exponent";
                return false;
            }
            while (digit()) ++pos_;
        }
        double d = 0.0;
        if (!parseDoubleClassic(t_.substr(start, pos_ - start), d)) {
            pos_ = start;
            err_ = "number out of range";
            return false;
        }
        out = Value(d);
        return true;
    }

    static void appendUtf8(std::string& s, std::uint32_t cp) {
        if (cp < 0x80) {
            s += static_cast<char>(cp);
        } else if (cp < 0x800) {
            s += static_cast<char>(0xC0 | (cp >> 6));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            s += static_cast<char>(0xE0 | (cp >> 12));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            s += static_cast<char>(0xF0 | (cp >> 18));
            s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool hex4(std::uint32_t& cp) {
        if (pos_ + 4 > t_.size()) {
            err_ = "truncated \\u escape";
            return false;
        }
        cp = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = t_[pos_++];
            cp <<= 4;
            if (c >= '0' && c <= '9') cp |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') cp |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') cp |= static_cast<std::uint32_t>(c - 'A' + 10);
            else {
                err_ = "invalid \\u escape";
                return false;
            }
        }
        return true;
    }

    /// Strict UTF-8 (RFC 3629): copies the multi-byte sequence whose lead byte was just read.
    /// Rejects stray continuation bytes, overlong forms (C0, C1, E0 80..9F, F0 80..8F), surrogates
    /// (ED A0..BF), code points above U+10FFFF (F4 90.., F5..FF) and truncated sequences.
    bool copyUtf8Sequence(std::string& s) {
        const auto lead = static_cast<unsigned char>(t_[pos_ - 1]);
        std::size_t extra = 0;
        unsigned lo = 0x80, hi = 0xBF; // allowed range of the first continuation byte
        if (lead >= 0xC2 && lead <= 0xDF) extra = 1;
        else if (lead >= 0xE0 && lead <= 0xEF) {
            extra = 2;
            if (lead == 0xE0) lo = 0xA0;
            if (lead == 0xED) hi = 0x9F;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            extra = 3;
            if (lead == 0xF0) lo = 0x90;
            if (lead == 0xF4) hi = 0x8F;
        }
        if (extra == 0 || pos_ + extra > t_.size()) {
            --pos_;
            err_ = "invalid UTF-8 in string";
            return false;
        }
        for (std::size_t i = 0; i < extra; ++i) {
            const auto b = static_cast<unsigned char>(t_[pos_ + i]);
            if (b < (i == 0 ? lo : 0x80u) || b > (i == 0 ? hi : 0xBFu)) {
                --pos_;
                err_ = "invalid UTF-8 in string";
                return false;
            }
        }
        s += t_[pos_ - 1];
        s.append(t_.substr(pos_, extra));
        pos_ += extra;
        return true;
    }

    bool parseString(std::string& s) {
        ++pos_; // opening quote
        while (true) {
            if (pos_ >= t_.size()) {
                err_ = "unterminated string";
                return false;
            }
            const char c = t_[pos_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) {
                --pos_;
                err_ = "control character in string";
                return false;
            }
            if (static_cast<unsigned char>(c) >= 0x80) {
                if (!copyUtf8Sequence(s)) return false;
                continue;
            }
            if (c != '\\') {
                s += c;
                continue;
            }
            if (pos_ >= t_.size()) {
                err_ = "unterminated escape";
                return false;
            }
            const char e = t_[pos_++];
            switch (e) {
            case '"': s += '"'; break;
            case '\\': s += '\\'; break;
            case '/': s += '/'; break;
            case 'b': s += '\b'; break;
            case 'f': s += '\f'; break;
            case 'n': s += '\n'; break;
            case 'r': s += '\r'; break;
            case 't': s += '\t'; break;
            case 'u': {
                std::uint32_t cp = 0;
                if (!hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    std::uint32_t lo = 0;
                    if (t_.substr(pos_, 2) != "\\u") {
                        err_ = "unpaired surrogate";
                        return false;
                    }
                    pos_ += 2;
                    if (!hex4(lo)) return false;
                    if (lo < 0xDC00 || lo > 0xDFFF) {
                        err_ = "invalid low surrogate";
                        return false;
                    }
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    err_ = "unpaired surrogate";
                    return false;
                }
                appendUtf8(s, cp);
                break;
            }
            default: --pos_; err_ = "invalid escape"; return false;
            }
        }
    }

    bool parseArray(Value& out, int depth) {
        ++pos_;
        out = Value::array();
        skipWs();
        if (pos_ < t_.size() && t_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (true) {
            skipWs();
            Value item;
            path_.push_back({nullptr, out.size()});
            if (!parseValue(item, depth + 1)) return false;
            path_.pop_back();
            out.push(std::move(item));
            skipWs();
            if (pos_ >= t_.size()) {
                err_ = "unterminated array";
                return false;
            }
            if (t_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (t_[pos_] == ']') {
                ++pos_;
                return true;
            }
            err_ = "',' or ']' expected";
            return false;
        }
    }

    bool parseObject(Value& out, int depth) {
        ++pos_;
        out = Value::object();
        skipWs();
        if (pos_ < t_.size() && t_[pos_] == '}') {
            ++pos_;
            return true;
        }
        // Key to position. A look through the object per key would take minutes for a megabyte of keys.
        struct Place {
            std::size_t at = 0;
            bool reported = false;
        };
        std::map<std::string, Place, std::less<>> places;
        while (true) {
            skipWs();
            if (pos_ >= t_.size() || t_[pos_] != '"') {
                err_ = "string key expected";
                return false;
            }
            const std::size_t keyAt = pos_;
            std::string key;
            if (!parseString(key)) return false;
            const auto [known, isNew] = places.try_emplace(key, Place{out.size(), false});
            if (rejectDuplicates_ && !isNew) {
                pos_ = keyAt;
                err_ = "duplicate key \"" + key + "\"";
                return false;
            }
            if (!isNew && !known->second.reported) {
                known->second.reported = true;
                reportDuplicate(key);
            }
            skipWs();
            if (pos_ >= t_.size() || t_[pos_] != ':') {
                err_ = "':' expected";
                return false;
            }
            ++pos_;
            skipWs();
            Value v;
            path_.push_back({&key, 0});
            if (!parseValue(v, depth + 1)) return false;
            path_.pop_back();
            if (isNew) out.append(std::move(key), std::move(v));
            else out.valueAt(known->second.at) = std::move(v); // the last one wins, at the place of the first
            skipWs();
            if (pos_ >= t_.size()) {
                err_ = "unterminated object";
                return false;
            }
            if (t_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (t_[pos_] == '}') {
                ++pos_;
                return true;
            }
            err_ = "',' or '}' expected";
            return false;
        }
    }

    std::string_view t_;
    bool rejectDuplicates_ = false;
    std::size_t pos_ = 0;
    std::string err_;
    std::vector<Step> path_; ///< left as it is by a failed parse
    std::vector<std::string> duplicates_;
    bool moreDuplicates_ = false;
};

void writeString(const std::string& s, std::string& out) {
    static constexpr char kHex[] = "0123456789abcdef";
    out += '"';
    for (char c : s) {
        const auto u = static_cast<unsigned char>(c);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        default:
            if (u < 0x20) {
                out += "\\u00";
                out += kHex[u >> 4];
                out += kHex[u & 0xF];
            } else {
                out += c;
            }
        }
    }
    out += '"';
}

bool isScalar(const Value& v) { return !v.isArray() && !v.isObject(); }

void indentTo(std::string& out, int level) { out.append(static_cast<std::size_t>(level) * 2, ' '); }

void writeValue(const Value& v, std::string& out, int level) {
    switch (v.kind()) {
    case Value::Kind::Null: out += "null"; return;
    case Value::Kind::Bool: out += v.asBool() ? "true" : "false"; return;
    case Value::Kind::Number: out += formatNumber(v.asNumber()); return;
    case Value::Kind::String: writeString(v.asString(), out); return;
    case Value::Kind::Array: {
        if (v.size() == 0) {
            out += "[]";
            return;
        }
        bool scalars = true;
        for (std::size_t i = 0; i < v.size(); ++i) scalars = scalars && isScalar(v.at(i));
        if (scalars) {
            out += '[';
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (i) out += ", ";
                writeValue(v.at(i), out, level);
            }
            out += ']';
            return;
        }
        out += "[\n";
        for (std::size_t i = 0; i < v.size(); ++i) {
            indentTo(out, level + 1);
            writeValue(v.at(i), out, level + 1);
            out += i + 1 < v.size() ? ",\n" : "\n";
        }
        indentTo(out, level);
        out += ']';
        return;
    }
    case Value::Kind::Object: {
        if (v.size() == 0) {
            out += "{}";
            return;
        }
        out += "{\n";
        for (std::size_t i = 0; i < v.size(); ++i) {
            indentTo(out, level + 1);
            writeString(v.keyAt(i), out);
            out += ": ";
            writeValue(v.valueAt(i), out, level + 1);
            out += i + 1 < v.size() ? ",\n" : "\n";
        }
        indentTo(out, level);
        out += '}';
        return;
    }
    }
}

} // namespace

Value Value::fromFloat(float f) {
    double d = 0.0;
    parseDoubleClassic(formatFloat(f), d);
    return Value(d);
}

void Value::push(Value v) {
    if (kind_ != Kind::Array) *this = array();
    items_.push_back(std::move(v));
}

const Value* Value::get(std::string_view key) const noexcept {
    if (kind_ != Kind::Object) return nullptr;
    for (std::size_t i = keys_.size(); i-- > 0;)
        if (keys_[i] == key) return &items_[i];
    return nullptr;
}

Value& Value::set(std::string key, Value v) {
    if (kind_ != Kind::Object) *this = object();
    for (std::size_t i = 0; i < keys_.size(); ++i)
        if (keys_[i] == key) {
            items_[i] = std::move(v);
            return items_[i];
        }
    return append(std::move(key), std::move(v));
}

Value& Value::append(std::string key, Value v) {
    if (kind_ != Kind::Object) *this = object();
    keys_.push_back(std::move(key));
    items_.push_back(std::move(v));
    return items_.back();
}

ParseResult parse(std::string_view text, Value& out) { return parse(text, out, ParseOptions{}); }

ParseResult parse(std::string_view text, Value& out, const ParseOptions& options) {
    out = Value();
    Parser p(text, options.rejectDuplicateKeys);
    Value tmp;
    auto r = p.run(tmp);
    if (r.ok) out = std::move(tmp);
    return r;
}

std::string write(const Value& v) {
    std::string out;
    writeValue(v, out, 0);
    out += '\n';
    return out;
}

std::string formatNumber(double d) {
    if (!std::isfinite(d)) return "0"; // JSON has no NaN or Inf; callers never store them
    if (d == 0.0) return "0";
    if (std::abs(d) < 1e15 && d == std::trunc(d)) return formatClassic(d, 17);
    for (int p = 1; p <= 17; ++p) {
        const auto s = formatClassic(d, p);
        double back = 0.0;
        if (parseDoubleClassic(s, back) && back == d) return s;
    }
    return formatClassic(d, 17);
}

std::string formatFloat(float f) {
    if (!std::isfinite(f) || f == 0.0f) return "0";
    if (std::abs(f) < 1e7f && f == std::trunc(f)) return formatClassic(static_cast<double>(f), 9);
    // Round trip through double, exactly as the loader converts (decimal -> double -> float).
    for (int p = 1; p <= 9; ++p) {
        const auto s = formatClassic(static_cast<double>(f), p);
        double back = 0.0;
        if (parseDoubleClassic(s, back) && static_cast<float>(back) == f) return s;
    }
    return formatClassic(static_cast<double>(f), 9);
}

} // namespace km::engine::json
