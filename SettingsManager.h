#pragma once
#include <string>
#include <fstream>
#include <iostream>
#include <vector>
#include <map>
#include "OtterCreatAlpha3.5/OtterJSON.h"

struct AppConfig {
    // Dock Position
    bool fixedPosition = false;
    int fixedX = 0;
    int fixedY = 0;

    // Appearance
    float dockScale = 1.0f;
    int maxIcons = 20;
    float iconSpacing = 24.0f;
    float iconSize = 64.0f;

    int dockWidth = 1100;
    int dockHeight = 80;
    int tipHeight = 40;
    float timeFontSize = 32.0f;
    float dateFontSize = 16.0f;
    float tipFontSize = 14.0f;

    int dockMode = 0;

    // Colors (R, G, B, A)
    struct Color { float r, g, b, a; };
    Color dockColor = { 1.0f, 1.0f, 1.0f, 0.9f };
    Color waveColor = { 0.2f, 0.8f, 1.0f, 0.6f };
    Color timeColor = { 0.1f, 0.1f, 0.1f, 0.95f };
    Color dateColor = { 0.4f, 0.4f, 0.4f, 0.8f };
    Color weatherColor = { 0.2f, 0.2f, 0.2f, 0.9f };

    // Font
    std::string fontFamily = "Segoe UI";

    // Features
    bool enableAudioWave = true;
    bool autoStart = false;
    bool afkEnabled = true;       // 长时间无鼠标进入 dock 时隐藏图标显示时钟
    float afkTimeout = 5.0f;      // AFK 超时秒数（默认5秒）
    bool allowDrag = true;        // 是否允许拖动 Dock 窗口
    bool tipAtBottom = false;     // 名字气泡显示在底部（false=顶部）
    bool waveAtBottom = false;    // 音浪显示在底部（false=顶部）

    // 毛玻璃效果
    bool enableBlur = true;       // 启用毛玻璃效果
    float blurStrength = 20.0f;   // 模糊强度（0-100）
    float blurOpacity = 0.3f;     // 颜色叠加层透明度（0-1）
    int blurMode = 0;             // 模糊模式 (0=高斯, 1=方向, 2=径向, 3=缩放, 4=方框, 5=复合)
    bool enableLiquidGlass = true; // 启用液态玻璃边缘效果
    float liquidGlassIntensity = 0.5f; // 液态玻璃强度（0-1）

    struct CustomLink {
        std::string name;
        std::string path;
        std::string iconPath;
    };
    std::vector<CustomLink> customLinks;

    // Helper to serialize color
    static nlohmann::json ColorToJson(const Color& c) {
        return { {"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a} };
    }

    // Helper to deserialize color
    static Color JsonToColor(const nlohmann::json& j) {
        if (j.is_object() && j.contains("r")) {
            return { j["r"], j["g"], j["b"], j["a"] };
        }
        return { 1.0f, 1.0f, 1.0f, 1.0f }; // Default white
    }
};

class SettingsManager {
public:
    AppConfig config;
    std::string configPath = "config.json";

    SettingsManager() {
        Load();
    }

    void Load() {
        std::ifstream file(configPath);
        if (file.is_open()) {
            try {
                nlohmann::json j;
                file >> j;
                
                if (j.contains("fixedPosition")) config.fixedPosition = j["fixedPosition"];
                if (j.contains("fixedX")) config.fixedX = j["fixedX"];
                if (j.contains("fixedY")) config.fixedY = j["fixedY"];
                
                if (j.contains("dockScale")) config.dockScale = j["dockScale"];
                if (j.contains("maxIcons")) config.maxIcons = j["maxIcons"];
                if (j.contains("iconSpacing")) config.iconSpacing = j["iconSpacing"];
                if (j.contains("iconSize")) config.iconSize = j["iconSize"];
                if (j.contains("dockWidth")) config.dockWidth = j["dockWidth"];
                if (j.contains("dockHeight")) config.dockHeight = j["dockHeight"];
                if (j.contains("tipHeight")) config.tipHeight = j["tipHeight"];
                if (j.contains("timeFontSize")) config.timeFontSize = j["timeFontSize"];
                if (j.contains("dateFontSize")) config.dateFontSize = j["dateFontSize"];
                if (j.contains("tipFontSize")) config.tipFontSize = j["tipFontSize"];
                if (j.contains("dockMode")) config.dockMode = j["dockMode"];
                
                if (j.contains("dockColor")) config.dockColor = AppConfig::JsonToColor(j["dockColor"]);
                if (j.contains("waveColor")) config.waveColor = AppConfig::JsonToColor(j["waveColor"]);
                if (j.contains("timeColor")) config.timeColor = AppConfig::JsonToColor(j["timeColor"]);
                if (j.contains("dateColor")) config.dateColor = AppConfig::JsonToColor(j["dateColor"]);
                if (j.contains("weatherColor")) config.weatherColor = AppConfig::JsonToColor(j["weatherColor"]);
                
                if (j.contains("fontFamily")) config.fontFamily = j["fontFamily"];
                
                if (j.contains("enableAudioWave")) config.enableAudioWave = j["enableAudioWave"];
                if (j.contains("autoStart")) config.autoStart = j["autoStart"];
                if (j.contains("afkEnabled")) config.afkEnabled = j["afkEnabled"];
                if (j.contains("afkTimeout")) config.afkTimeout = j["afkTimeout"];
                if (j.contains("allowDrag")) config.allowDrag = j["allowDrag"];
                if (j.contains("tipAtBottom")) config.tipAtBottom = j["tipAtBottom"];
                if (j.contains("waveAtBottom")) config.waveAtBottom = j["waveAtBottom"];

                if (j.contains("enableBlur")) config.enableBlur = j["enableBlur"];
                if (j.contains("blurStrength")) config.blurStrength = j["blurStrength"];
                if (j.contains("blurOpacity")) config.blurOpacity = j["blurOpacity"];
                if (j.contains("blurMode")) config.blurMode = j["blurMode"];
                if (j.contains("enableLiquidGlass")) config.enableLiquidGlass = j["enableLiquidGlass"];
                if (j.contains("liquidGlassIntensity")) config.liquidGlassIntensity = j["liquidGlassIntensity"];

                if (j.contains("customLinks") && j["customLinks"].is_array()) {
                    config.customLinks.clear();
                    for (auto& item : j["customLinks"]) {
                        AppConfig::CustomLink link;
                        if (item.contains("name")) link.name = item["name"];
                        if (item.contains("path")) link.path = item["path"];
                        if (item.contains("iconPath")) link.iconPath = item["iconPath"];
                        if (!link.path.empty()) config.customLinks.push_back(link);
                    }
                }
            } catch (...) {
                // Ignore errors
            }
            file.close();
        }
    }

    void Save() {
        nlohmann::json j;
        j["fixedPosition"] = config.fixedPosition;
        j["fixedX"] = config.fixedX;
        j["fixedY"] = config.fixedY;
        
        j["dockScale"] = config.dockScale;
        j["maxIcons"] = config.maxIcons;
        j["iconSpacing"] = config.iconSpacing;
        j["iconSize"] = config.iconSize;
        j["dockWidth"] = config.dockWidth;
        j["dockHeight"] = config.dockHeight;
        j["tipHeight"] = config.tipHeight;
        j["timeFontSize"] = config.timeFontSize;
        j["dateFontSize"] = config.dateFontSize;
        j["tipFontSize"] = config.tipFontSize;
        j["dockMode"] = config.dockMode;
        
        j["dockColor"] = AppConfig::ColorToJson(config.dockColor);
        j["waveColor"] = AppConfig::ColorToJson(config.waveColor);
        j["timeColor"] = AppConfig::ColorToJson(config.timeColor);
        j["dateColor"] = AppConfig::ColorToJson(config.dateColor);
        j["weatherColor"] = AppConfig::ColorToJson(config.weatherColor);
        
        j["fontFamily"] = config.fontFamily;
        
        j["enableAudioWave"] = config.enableAudioWave;
        j["autoStart"] = config.autoStart;
        j["afkEnabled"] = config.afkEnabled;
        j["afkTimeout"] = config.afkTimeout;
        j["allowDrag"] = config.allowDrag;
        j["tipAtBottom"] = config.tipAtBottom;
        j["waveAtBottom"] = config.waveAtBottom;

        j["enableBlur"] = config.enableBlur;
        j["blurStrength"] = config.blurStrength;
        j["blurOpacity"] = config.blurOpacity;
        j["blurMode"] = config.blurMode;
        j["enableLiquidGlass"] = config.enableLiquidGlass;
        j["liquidGlassIntensity"] = config.liquidGlassIntensity;

        nlohmann::json linksJson = nlohmann::json::array();
        for (const auto& link : config.customLinks) {
            nlohmann::json item;
            item["name"] = link.name;
            item["path"] = link.path;
            item["iconPath"] = link.iconPath;
            linksJson.push_back(item);
        }
        j["customLinks"] = linksJson;

        std::ofstream file(configPath);
        if (file.is_open()) {
            file << j.dump(4);
            file.close();
        }
    }
};
