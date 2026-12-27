#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace doodle {

struct JsonError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Json {
public:
    using Array = std::vector<Json>;
    using Object = std::vector<std::pair<std::string, Json>>;

    enum class Type { Null, Bool, Int, Double, String, Array, Object };

    Json() : data_(std::monostate{}) {}
    Json(std::nullptr_t) : data_(std::monostate{}) {}
    Json(bool b) : data_(b) {}
    Json(int i) : data_(static_cast<int64_t>(i)) {}
    Json(int64_t i) : data_(i) {}
    Json(size_t u) : data_(static_cast<int64_t>(u)) {}
    Json(double d) : data_(d) {}
    Json(const char* s) : data_(std::string(s)) {}
    Json(std::string s) : data_(std::move(s)) {}
    Json(std::string_view s) : data_(std::string(s)) {}
    Json(Array a) : data_(std::move(a)) {}
    Json(Object o) : data_(std::move(o)) {}

    static Json array() { return Json(Array{}); }
    static Json object() { return Json(Object{}); }

    Type type() const noexcept { return static_cast<Type>(data_.index()); }
    bool is_null() const noexcept { return type() == Type::Null; }
    bool is_bool() const noexcept { return type() == Type::Bool; }
    bool is_int() const noexcept { return type() == Type::Int; }
    bool is_double() const noexcept { return type() == Type::Double; }
    bool is_number() const noexcept { return is_int() || is_double(); }
    bool is_string() const noexcept { return type() == Type::String; }
    bool is_array() const noexcept { return type() == Type::Array; }
    bool is_object() const noexcept { return type() == Type::Object; }

    bool as_bool() const {
        if (!is_bool()) throw JsonError("Expected bool");
        return std::get<bool>(data_);
    }
    int64_t as_int() const {
        if (!is_int()) throw JsonError("Expected int");
        return std::get<int64_t>(data_);
    }
    double as_number() const {
        if (is_int()) return static_cast<double>(std::get<int64_t>(data_));
        if (is_double()) return std::get<double>(data_);
        throw JsonError("Expected number");
    }
    const std::string& as_string() const {
        if (!is_string()) throw JsonError("Expected string");
        return std::get<std::string>(data_);
    }
    const Array& as_array() const {
        if (!is_array()) throw JsonError("Expected array");
        return std::get<Array>(data_);
    }
    Array& as_array() {
        if (!is_array()) throw JsonError("Expected array");
        return std::get<Array>(data_);
    }
    const Object& as_object() const {
        if (!is_object()) throw JsonError("Expected object");
        return std::get<Object>(data_);
    }
    Object& as_object() {
        if (!is_object()) throw JsonError("Expected object");
        return std::get<Object>(data_);
    }

    const Json* find(std::string_view key) const noexcept {
        if (!is_object()) return nullptr;
        for (const auto& [k, v] : std::get<Object>(data_)) {
            if (k == key) return &v;
        }
        return nullptr;
    }

    Json* find(std::string_view key) noexcept {
        if (!is_object()) return nullptr;
        for (auto& [k, v] : std::get<Object>(data_)) {
            if (k == key) return &v;
        }
        return nullptr;
    }

    bool contains(std::string_view key) const noexcept { return find(key) != nullptr; }

    const Json& at(std::string_view key) const {
        const Json* p = find(key);
        if (!p) throw JsonError("Missing key: " + std::string(key));
        return *p;
    }

    Json& operator[](std::string_view key) {
        if (!is_object()) data_ = Object{};
        auto& obj = std::get<Object>(data_);
        for (auto& [k, v] : obj) {
            if (k == key) return v;
        }
        obj.emplace_back(std::string(key), Json{});
        return obj.back().second;
    }

    void set(std::string key, Json val) {
        if (!is_object()) data_ = Object{};
        auto& obj = std::get<Object>(data_);
        for (auto& [k, v] : obj) {
            if (k == key) {
                v = std::move(val);
                return;
            }
        }
        obj.emplace_back(std::move(key), std::move(val));
    }

    void push_back(Json val) {
        if (!is_array()) data_ = Array{};
        std::get<Array>(data_).push_back(std::move(val));
    }

    static Json parse(std::string_view input, int max_depth = 64);
    std::string dump() const;
    void dump_to(std::string& out) const;

    static void append_escaped_string(std::string& out, std::string_view s);

private:
    std::variant<std::monostate, bool, int64_t, double, std::string, Array, Object> data_;
};

}  // namespace doodle
