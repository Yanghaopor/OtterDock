
#pragma once

#include <string>
#include <optional>
#include "nlohmann/json.hpp"

namespace Otter {

/**
 * @class Json
 * @brief nlohmann::json 的一个面向对象的、更安全的包装器。
 *
 * 这个类封装了 nlohmann::json 的常用功能，提供了一套更简洁、
 * 更符合 Otter 框架风格的接口，并增强了类型安全访问。
 */
class Json {
private:
    nlohmann::json m_json;

public:
    // 构造函数
    Json() : m_json(nlohmann::json::object()) {}
    Json(const nlohmann::json& j) : m_json(j) {}
    Json(nlohmann::json&& j) : m_json(std::move(j)) {}

    /**
     * @brief 从一个JSON字符串解析数据。
     * @param jsonString 要解析的字符串。
     * @return 一个包含解析后数据的 Otter::Json 对象。如果解析失败，返回一个空的JSON对象。
     */
    static Json Parse(const std::string& jsonString) {
        try {
            return nlohmann::json::parse(jsonString);
        } catch (const nlohmann::json::parse_error& e) {
            // 在实际项目中，这里可能需要记录错误日志
            // std::cerr << "JSON parse error: " << e.what() << std::endl;
            return nlohmann::json::object();
        }
    }

    /**
     * @brief 将JSON对象序列化为字符串。
     * @param pretty 是否进行格式化（美化）输出。
     * @return JSON对象的字符串表示。
     */
    std::string ToString(bool pretty = false) const {
        try {
            return m_json.dump(pretty ? 4 : -1);
        } catch (const nlohmann::json::type_error& e) {
            return "{}";
        }
    }

    /**
     * @brief 通过键名访问子对象或值（支持链式调用）。
     * @param key 对象的键名。
     * @return 一个包装了子对象的 Otter::Json 对象。
     */
    Json operator[](const std::string& key) {
        // 如果当前不是一个对象，则将其转换为空对象以支持链式赋值
        if (!m_json.is_object()) {
            m_json = nlohmann::json::object();
        }
        return m_json[key];
    }

    /**
     * @brief 通过索引访问数组元素（支持链式调用）。
     * @param index 数组的索引。
     * @return 一个包装了子对象的 Otter::Json 对象。
     */
    Json operator[](size_t index) {
        // 如果当前不是一个数组，则将其转换为空数组以支持链式赋值
        if (!m_json.is_array()) {
            m_json = nlohmann::json::array();
        }
        return m_json[index];
    }

    /**
     * @brief 为指定的键设置一个值。
     * @tparam T 值的类型。
     * @param key 对象的键名。
     * @param value 要设置的值。
     */
    template<typename T>
    void SetValue(const std::string& key, const T& value) {
        if (!m_json.is_object()) {
            m_json = nlohmann::json::object();
        }
        m_json[key] = value;
    }

    /**
     * @brief 安全地获取一个指定类型的值。
     * @tparam T 期望返回的值的类型。
     * @param key 对象的键名。
     * @param defaultValue 如果键不存在或类型不匹配时返回的默认值。
     * @return 获取到的值或默认值。
     */
    template<typename T>
    T GetValue(const std::string& key, const T& defaultValue = T{}) const {
        if (m_json.is_object() && m_json.contains(key) && m_json[key].is_number()) {
            return m_json.value(key, defaultValue);
        }
        return defaultValue;
    }

    /**
     * @brief 检查JSON对象是否包含指定的键。
     * @param key 要检查的键名。
     * @return 如果存在则返回 true，否则返回 false。
     */
    bool Contains(const std::string& key) const {
        return m_json.is_object() && m_json.contains(key);
    }

    /**
     * @brief 向JSON数组中添加一个元素。
     * @tparam T 元素值的类型。
     * @param value 要添加的值。
     */
    template<typename T>
    void Add(const T& value) {
        if (!m_json.is_array()) {
            m_json = nlohmann::json::array();
        }
        m_json.push_back(value);
    }

    // 类型检查
    bool IsObject() const { return m_json.is_object(); }
    bool IsArray() const { return m_json.is_array(); }
    bool IsString() const { return m_json.is_string(); }
    bool IsNumber() const { return m_json.is_number(); }
    bool IsBool() const { return m_json.is_boolean(); }
    bool IsNull() const { return m_json.is_null(); }
};

// GetValue 对 std::string 的特化版本
template<>
inline std::string Json::GetValue<std::string>(const std::string& key, const std::string& defaultValue) const {
    if (m_json.is_object() && m_json.contains(key) && m_json[key].is_string()) {
        return m_json.value(key, defaultValue);
    }
    return defaultValue;
}

} // namespace Otter
