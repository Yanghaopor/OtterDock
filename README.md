# OtterDock

一个现代化的 Windows 桌面 Dock 应用，具有毛玻璃效果和液态玻璃边缘。

## 特性

### 核心功能
- 🎨 **6种模糊渲染模式**
  - 高斯模糊
  - 方向模糊
  - 径向模糊
  - 缩放模糊
  - 方框模糊
  - 复合模糊

- 💧 **液态玻璃效果**
  - 反射 + 折射 + 动态变形的复合渲染
  - 基于分形噪声的液体不规则性模拟
  - 镜面反射光照效果
  - 位移映射实现的液态扭曲
  - 可调节强度和覆盖范围

- 🎵 **音频可视化**
  - 实时音频波形显示
  - 可配置显示位置（顶部/底部）

- ⏰ **时间和天气显示**
  - 实时时钟显示
  - 自动获取地理位置
  - 天气信息显示（基于 Open-Meteo API）

- 🎯 **智能交互**
  - 图标悬浮放大效果
  - 弹簧物理动画
  - AFK 模式（长时间无交互自动隐藏图标）
  - 可自定义拖动控制

### 外观定制
- 圆角矩形设计
- 可调节 Dock 尺寸和缩放
- 自定义颜色（Dock、波形、时间、日期、天气）
- 可配置图标大小和间距
- 毛玻璃透明度和强度调节

### 系统集成
- 开机自启动
- 固定位置模式
- 任务栏隐藏
- 控制台窗口隐藏
- 支持桌面快捷方式和自定义链接

## 技术栈

- **渲染引擎**: Direct2D
- **框架**: Otter (自研图形框架)
- **音频**: Windows Audio Session API (WASAPI)
- **网络**: WinINet
- **配置**: JSON (nlohmann/json)

## 构建

### 要求
- Windows 10/11
- Visual Studio 2019 或更高版本
- Windows SDK

### 编译
```bash
# 使用 Visual Studio 打开项目
# 或使用命令行编译
cl MAIN.cpp /std:c++17 /EHsc /link gdi32.lib user32.lib ole32.lib oleaut32.lib uuid.lib d2d1.lib dwrite.lib wininet.lib shell32.lib windowscodecs.lib dwmapi.lib comctl32.lib comdlg32.lib winmm.lib
```

## 使用

### 基本操作
- **中键拖动**: 移动 Dock 窗口（需启用拖动）
- **鼠标悬浮**: 图标放大效果
- **滚轮**: 滚动图标列表
- **右键**: 打开设置面板

### 设置选项
- **固定位置**: 锁定 Dock 位置
- **开机自启**: 系统启动时自动运行
- **允许拖动**: 启用/禁用窗口拖动
- **AFK 模式**: 长时间无交互时隐藏图标
- **毛玻璃效果**: 启用背景模糊
- **液态玻璃**: 启用边缘折射效果

## 配置文件

配置保存在 `config.json`，包含所有自定义设置：

```json
{
  "fixedPosition": false,
  "fixedX": 0,
  "fixedY": 0,
  "dockScale": 1.0,
  "enableBlur": true,
  "blurStrength": 20.0,
  "blurMode": 0,
  "enableLiquidGlass": true,
  "liquidGlassIntensity": 0.5,
  "customLinks": []
}
```

## 液态玻璃算法

液态玻璃效果基于 SVG 滤镜链实现：

1. **分形噪声生成** (`feTurbulence`)
   - 生成随机噪声模拟液体不规则性

2. **高斯模糊软化** (`feGaussianBlur`)
   - 软化噪声边缘

3. **镜面反射光照** (`feSpecularLighting`)
   - 创建玻璃质感的高光反射

4. **位移映射** (`feDisplacementMap`)
   - 根据噪声图进行像素位移，形成液态扭曲

5. **复合合成**
   - 将扭曲效果和镜面反射合成

## 许可证

MIT License

## 贡献

欢迎提交 Issue 和 Pull Request！

## 致谢

- Otter 图形框架
- nlohmann/json
- Open-Meteo API
- ip-api.com
