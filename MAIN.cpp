// Saver_6 Desktop Shell
// Otter framework + WebView2 chat UI + Saver_6 HTTP API

#include "OtterCreatAlpha3.5/Otter.h"
#include "OtterCreatAlpha3.5/Otter2D.h"
#include <mediaerr.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <string>
#include <vector>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <wininet.h>
#include <thread>
#include <mutex>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "comctl32.lib")
#include <commctrl.h>
#include <commdlg.h>
#include "AudioVisualizer.h"
#include "SettingsManager.h"
#include "SimpleGUI.h"

#pragma comment(lib, "comdlg32.lib")

AudioVisualizer g_visualizer;

// ---- Dock 图标项 ----
struct DockItem {
	std::wstring path;       // 文件完整路径
	std::wstring name;       // 显示名
	ComPtr<ID2D1Bitmap> bitmap; // D2D 图标位图
};

SettingsManager settings;
SimpleGUI gui;

// String Conversion
static std::wstring StringToWString(const std::string& s) {
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    if (len == 0) return L"";
    std::wstring ws(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &ws[0], len);
    return ws;
}

static std::string WStringToString(const std::wstring& ws) {
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, NULL, 0, NULL, NULL);
    if (len == 0) return "";
    std::string s(len, 0);
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), -1, &s[0], len, NULL, NULL);
    return s;
}

// 天气信息结构
struct WeatherInfo {
    std::wstring location;
    std::wstring condition;
    std::wstring temperature;
    std::wstring icon;
    std::mutex dataMutex;

    WeatherInfo() {
        location = L"获取中...";
        condition = L"--";
        temperature = L"--°C";
        icon = L"🌤";
    }

    void Update() {
        // 在后台线程中获取天气，避免阻塞主线程
        std::thread([this]() {
            FetchWeatherFromAPI();
        }).detach();
    }

    void FetchWeatherFromAPI() {
        std::cout << "[Weather] 开始获取天气信息..." << std::endl;

        // 步骤1: 获取IP定位信息
        HINTERNET hInternet = InternetOpenW(L"WeatherApp/1.0", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (!hInternet) {
            SetDefaultValues(L"网络初始化失败");
            std::cout << "[Weather] 网络初始化失败" << std::endl;
            return;
        }

        // 获取地理位置
        HINTERNET hLocation = InternetOpenUrlW(hInternet,
            L"http://ip-api.com/json/?fields=status,message,country,regionName,city,lat,lon",
            NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);

        if (!hLocation) {
            InternetCloseHandle(hInternet);
            SetDefaultValues(L"定位失败");
            std::cout << "[Weather] 定位API连接失败" << std::endl;
            return;
        }

        char locationBuffer[2048] = {0};
        DWORD bytesRead = 0;

        if (!InternetReadFile(hLocation, locationBuffer, sizeof(locationBuffer) - 1, &bytesRead) || bytesRead == 0) {
            InternetCloseHandle(hLocation);
            InternetCloseHandle(hInternet);
            SetDefaultValues(L"读取定位失败");
            std::cout << "[Weather] 读取定位数据失败" << std::endl;
            return;
        }

        locationBuffer[bytesRead] = '\0';
        InternetCloseHandle(hLocation);

        std::cout << "[Weather] 定位数据: " << locationBuffer << std::endl;

        // 使用 nlohmann::json 解析定位数据
        try {
            nlohmann::json locationJson = nlohmann::json::parse(locationBuffer);

            if (!locationJson.contains("status") || locationJson["status"] != "success") {
                InternetCloseHandle(hInternet);
                SetDefaultValues(L"定位服务失败");
                std::cout << "[Weather] 定位服务返回失败状态" << std::endl;
                return;
            }

            double lat = locationJson["lat"];
            double lon = locationJson["lon"];
            std::string city = locationJson.value("city", "");
            std::string region = locationJson.value("regionName", "");

            std::cout << "[Weather] 位置: " << (city.empty() ? region : city)
                      << ", 坐标: " << lat << ", " << lon << std::endl;

            // 步骤2: 使用经纬度获取天气
            char weatherUrlBuf[512];
            sprintf_s(weatherUrlBuf,
                "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current_weather=true&timezone=auto",
                lat, lon);

            std::wstring weatherUrl = StringToWString(weatherUrlBuf);
            std::cout << "[Weather] 请求天气API..." << std::endl;

            HINTERNET hWeather = InternetOpenUrlW(hInternet, weatherUrl.c_str(),
                NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);

            if (!hWeather) {
                InternetCloseHandle(hInternet);
                SetDefaultValues(L"天气获取失败");
                std::cout << "[Weather] 天气API连接失败" << std::endl;
                return;
            }

            char weatherBuffer[4096] = {0};
            if (!InternetReadFile(hWeather, weatherBuffer, sizeof(weatherBuffer) - 1, &bytesRead) || bytesRead == 0) {
                InternetCloseHandle(hWeather);
                InternetCloseHandle(hInternet);
                SetDefaultValues(L"读取天气失败");
                std::cout << "[Weather] 读取天气数据失败" << std::endl;
                return;
            }

            weatherBuffer[bytesRead] = '\0';
            InternetCloseHandle(hWeather);
            InternetCloseHandle(hInternet);

            std::cout << "[Weather] 天气数据: " << weatherBuffer << std::endl;

            // 使用 nlohmann::json 解析天气数据
            nlohmann::json weatherJson = nlohmann::json::parse(weatherBuffer);

            if (!weatherJson.contains("current_weather")) {
                SetDefaultValues(L"天气数据格式错误");
                std::cout << "[Weather] 缺少 current_weather 字段" << std::endl;
                return;
            }

            auto currentWeather = weatherJson["current_weather"];

            if (!currentWeather.contains("temperature")) {
                SetDefaultValues(L"温度数据缺失");
                std::cout << "[Weather] 缺少 temperature 字段" << std::endl;
                return;
            }

            double temp = currentWeather["temperature"];
            int weatherCode = currentWeather.value("weathercode", 0);

            std::cout << "[Weather] 温度: " << temp << "°C, 天气代码: " << weatherCode << std::endl;

            wchar_t tempText[32];
            swprintf_s(tempText, L"%.1f°C", temp);

            // 根据天气代码获取天气状况和图标
            std::wstring weatherCondition;
            std::wstring weatherIcon;

            // WMO Weather interpretation codes
            if (weatherCode == 0) {
                weatherCondition = L"晴";
                weatherIcon = L"☀";
            } else if (weatherCode <= 3) {
                weatherCondition = L"多云";
                weatherIcon = L"☁";
            } else if (weatherCode <= 48) {
                weatherCondition = L"雾";
                weatherIcon = L"🌫";
            } else if (weatherCode <= 67) {
                weatherCondition = L"雨";
                weatherIcon = L"🌧";
            } else if (weatherCode <= 77) {
                weatherCondition = L"雪";
                weatherIcon = L"❄";
            } else if (weatherCode <= 82) {
                weatherCondition = L"阵雨";
                weatherIcon = L"🌦";
            } else if (weatherCode <= 86) {
                weatherCondition = L"阵雪";
                weatherIcon = L"🌨";
            } else {
                weatherCondition = L"雷暴";
                weatherIcon = L"⚡";
            }

            // 构建位置字符串
            std::wstring locationStr = StringToWString(city.empty() ? region : city);

            // 线程安全更新
            std::lock_guard<std::mutex> lock(dataMutex);
            location = locationStr;
            temperature = tempText;
            condition = weatherCondition;
            icon = weatherIcon;

            std::cout << "[Weather] 天气更新成功: " << WStringToString(locationStr)
                      << ", " << WStringToString(tempText)
                      << ", " << WStringToString(weatherCondition) << std::endl;

        } catch (const std::exception& e) {
            InternetCloseHandle(hInternet);
            SetDefaultValues(L"JSON解析失败");
            std::cout << "[Weather] JSON解析异常: " << e.what() << std::endl;
        }
    }

    void SetDefaultValues(const std::wstring& reason = L"未知错误") {
        std::lock_guard<std::mutex> lock(dataMutex);
        location = L"无法获取";
        condition = reason;
        temperature = L"--°C";
        icon = L"🌤";
    }

    std::wstring GetConditionFromIcon(const std::wstring& iconStr) {
        if (iconStr.find(L"☀") != std::wstring::npos || iconStr.find(L"🌞") != std::wstring::npos) {
            return L"晴";
        } else if (iconStr.find(L"⛅") != std::wstring::npos || iconStr.find(L"🌤") != std::wstring::npos) {
            return L"多云";
        } else if (iconStr.find(L"☁") != std::wstring::npos || iconStr.find(L"🌥") != std::wstring::npos) {
            return L"阴";
        } else if (iconStr.find(L"🌧") != std::wstring::npos || iconStr.find(L"🌦") != std::wstring::npos) {
            return L"雨";
        } else if (iconStr.find(L"⛈") != std::wstring::npos || iconStr.find(L"🌩") != std::wstring::npos) {
            return L"雷雨";
        } else if (iconStr.find(L"🌨") != std::wstring::npos || iconStr.find(L"❄") != std::wstring::npos) {
            return L"雪";
        } else if (iconStr.find(L"🌫") != std::wstring::npos) {
            return L"雾";
        } else {
            return L"未知";
        }
    }

    std::wstring GetWeatherIcon(const std::wstring& condition) {
        std::wstring lower = condition;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::towlower);

        if (lower.find(L"晴") != std::wstring::npos || lower.find(L"sunny") != std::wstring::npos) {
            return L"☀";
        } else if (lower.find(L"多云") != std::wstring::npos || lower.find(L"cloud") != std::wstring::npos) {
            return L"☁";
        } else if (lower.find(L"雨") != std::wstring::npos || lower.find(L"rain") != std::wstring::npos) {
            return L"🌧";
        } else if (lower.find(L"雪") != std::wstring::npos || lower.find(L"snow") != std::wstring::npos) {
            return L"❄";
        } else if (lower.find(L"雷") != std::wstring::npos || lower.find(L"thunder") != std::wstring::npos) {
            return L"⚡";
        } else if (lower.find(L"雾") != std::wstring::npos || lower.find(L"fog") != std::wstring::npos) {
            return L"🌫";
        } else {
            return L"🌤";
        }
    }

    // 线程安全的获取方法
    std::wstring GetLocation() { std::lock_guard<std::mutex> lock(dataMutex); return location; }
    std::wstring GetCondition() { std::lock_guard<std::mutex> lock(dataMutex); return condition; }
    std::wstring GetTemperature() { std::lock_guard<std::mutex> lock(dataMutex); return temperature; }
    std::wstring GetIcon() { std::lock_guard<std::mutex> lock(dataMutex); return icon; }
};

WeatherInfo g_weatherInfo;

// Open File Dialog
static std::wstring OpenFileDialog(HWND hwnd) {
    OPENFILENAMEW ofn;       // common dialog box structure
    wchar_t szFile[260];       // buffer for file name

    // Initialize OPENFILENAME
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = szFile;
    // Set lpstrFile[0] to '\0' so that GetOpenFileName does not 
    // use the contents of szFile to initialize itself.
    ofn.lpstrFile[0] = '\0';
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.bmp;*.ico\0All\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn) == TRUE)
        return ofn.lpstrFile;
    return L"";
}

static std::wstring OpenTargetDialog(HWND hwnd) {
    OPENFILENAMEW ofn;
    wchar_t szFile[260];

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = szFile;
    ofn.lpstrFile[0] = '\0';
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = L"Apps\0*.exe;*.lnk;*.url;*.bat;*.cmd;*.ps1;*.msc;*.cpl\0All\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn) == TRUE)
        return ofn.lpstrFile;
    return L"";
}

// Auto Start Registry
static void SetAutoStart(bool enable) {
    HKEY hKey;
    const wchar_t* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
	if (RegOpenKeyExW(HKEY_CURRENT_USER, runKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
		if (RegCreateKeyExW(HKEY_CURRENT_USER, runKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
			return;
		}
	}
	if (enable) {
		wchar_t path[MAX_PATH];
		GetModuleFileNameW(NULL, path, MAX_PATH);
		std::wstring quotedPath = L"\"";
		quotedPath += path;
		quotedPath += L"\"";
		RegSetValueExW(hKey, L"Saver_6_Dock", 0, REG_SZ, (BYTE*)quotedPath.c_str(), (DWORD)((quotedPath.size() + 1) * sizeof(wchar_t)));
	} else {
		RegDeleteValueW(hKey, L"Saver_6_Dock");
    }
	RegCloseKey(hKey);
}

// Load Image from File (WIC)
static ComPtr<ID2D1Bitmap> LoadD2DBitmapFromFile(const std::wstring& path, ID2D1DeviceContext* dc) {
    if (path.empty() || !dc) return nullptr;

    ComPtr<IWICImagingFactory> wicFactory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));
    if (FAILED(hr)) return nullptr;

    ComPtr<IWICBitmapDecoder> decoder;
    hr = wicFactory->CreateDecoderFromFilename(path.c_str(), NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(hr)) return nullptr;

    ComPtr<IWICBitmapFrameDecode> frame;
    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr)) return nullptr;

    ComPtr<IWICFormatConverter> conv;
    hr = wicFactory->CreateFormatConverter(&conv);
    if (FAILED(hr)) return nullptr;

    hr = conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) return nullptr;

    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    ComPtr<ID2D1Bitmap> d2dBmp;
    hr = dc->CreateBitmapFromWicBitmap(conv.Get(), &props, &d2dBmp);
    if (FAILED(hr)) return nullptr;

    return d2dBmp;
}

// 将 HICON 转换为 D2D Bitmap
static ComPtr<ID2D1Bitmap> HIconToD2DBitmap(HICON hIcon, ID2D1DeviceContext* dc) {
    if (!hIcon || !dc) return nullptr;

    // 获取图标尺寸
    ICONINFO ii = {};
    if (!GetIconInfo(hIcon, &ii)) return nullptr;

    BITMAP bm = {};
    GetObject(ii.hbmColor ? ii.hbmColor : ii.hbmMask, sizeof(bm), &bm);
    int w = bm.bmWidth;
    int h = ii.hbmColor ? bm.bmHeight : bm.bmHeight / 2;
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask)  DeleteObject(ii.hbmMask);

    if (w <= 0 || h <= 0) return nullptr;

    // 用 WIC 从 HICON 创建位图
    ComPtr<IWICImagingFactory> wicFactory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
        CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));
    if (FAILED(hr)) return nullptr;

    ComPtr<IWICBitmap> wicBmp;
    hr = wicFactory->CreateBitmapFromHICON(hIcon, &wicBmp);
    if (FAILED(hr)) return nullptr;

    ComPtr<IWICFormatConverter> conv;
    hr = wicFactory->CreateFormatConverter(&conv);
    if (FAILED(hr)) return nullptr;

    hr = conv->Initialize(wicBmp.Get(), GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) return nullptr;

    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    ComPtr<ID2D1Bitmap> d2dBmp;
    hr = dc->CreateBitmapFromWicBitmap(conv.Get(), &props, &d2dBmp);
    if (FAILED(hr)) return nullptr;

    return d2dBmp;
}

static std::wstring GetFileNameFromPath(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return path;
    return path.substr(pos + 1);
}

static std::wstring GetDisplayNameFromPath(const std::wstring& path) {
    SHFILEINFOW sfi = {};
    DWORD_PTR ret = SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME);
    if (ret) return sfi.szDisplayName;
    return GetFileNameFromPath(path);
}

static ComPtr<ID2D1Bitmap> LoadSystemIconBitmap(const std::wstring& path, ID2D1DeviceContext* dc, HIMAGELIST hImgList) {
    SHFILEINFOW sfi = {};
    DWORD_PTR ret = SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_LARGEICON | SHGFI_DISPLAYNAME);
    if (!ret) return nullptr;

    HICON hIcon = nullptr;
    if (hImgList) {
        hIcon = ImageList_GetIcon(hImgList, sfi.iIcon, ILD_TRANSPARENT);
    }
    if (!hIcon) {
        SHFILEINFOW sfi2 = {};
        SHGetFileInfoW(path.c_str(), 0, &sfi2, sizeof(sfi2),
            SHGFI_ICON | SHGFI_LARGEICON);
        hIcon = sfi2.hIcon;
    }
    if (!hIcon) return nullptr;

    ComPtr<ID2D1Bitmap> bmp = HIconToD2DBitmap(hIcon, dc);
    DestroyIcon(hIcon);
    return bmp;
}

// 枚举桌面图标（包括桌面文件夹 + 公共桌面）
static std::vector<DockItem> LoadDesktopItems(ID2D1DeviceContext* dc) {
    std::vector<DockItem> items;

    // 获取系统大图标列表（不含快捷方式箭头的原始图标）
    HIMAGELIST hImgList = nullptr;
    {
        SHFILEINFOW sfiTemp = {};
        DWORD_PTR ret = SHGetFileInfoW(L"C:\\", 0, &sfiTemp, sizeof(sfiTemp),
            SHGFI_SYSICONINDEX | SHGFI_LARGEICON);
        if (ret) hImgList = (HIMAGELIST)ret;
    }

    int folders[] = { CSIDL_DESKTOPDIRECTORY, CSIDL_COMMON_DESKTOPDIRECTORY };
    for (int csidl : folders) {
        wchar_t desktopPath[MAX_PATH] = {};
        if (!SHGetSpecialFolderPathW(nullptr, desktopPath, csidl, FALSE)) continue;

        std::wstring pattern = std::wstring(desktopPath) + L"\\*";
        WIN32_FIND_DATAW fd = {};
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) continue;

        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; // 跳过文件夹

            std::wstring fullPath = std::wstring(desktopPath) + L"\\" + fd.cFileName;

            // 获取图标在系统图像列表中的索引（不含箭头合成）
            SHFILEINFOW sfi = {};
            DWORD_PTR ret = SHGetFileInfoW(fullPath.c_str(), 0, &sfi, sizeof(sfi),
                SHGFI_SYSICONINDEX | SHGFI_LARGEICON | SHGFI_DISPLAYNAME);
            if (!ret) continue;

            DockItem item;
            item.path = fullPath;
            item.name = sfi.szDisplayName;
            item.bitmap = LoadSystemIconBitmap(fullPath, dc, hImgList);

            if (item.bitmap) {
                items.push_back(std::move(item));
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
    }

    return items;
}

static std::vector<DockItem> LoadCustomItems(ID2D1DeviceContext* dc) {
    std::vector<DockItem> items;

    HIMAGELIST hImgList = nullptr;
    {
        SHFILEINFOW sfiTemp = {};
        DWORD_PTR ret = SHGetFileInfoW(L"C:\\", 0, &sfiTemp, sizeof(sfiTemp),
            SHGFI_SYSICONINDEX | SHGFI_LARGEICON);
        if (ret) hImgList = (HIMAGELIST)ret;
    }

    for (const auto& link : settings.config.customLinks) {
        if (link.path.empty()) continue;
        std::wstring pathW = StringToWString(link.path);
        DockItem item;
        item.path = pathW;
        if (!link.name.empty()) {
            item.name = StringToWString(link.name);
        } else {
            item.name = GetDisplayNameFromPath(pathW);
        }

        if (!link.iconPath.empty()) {
            item.bitmap = LoadD2DBitmapFromFile(StringToWString(link.iconPath), dc);
        }
        if (!item.bitmap) {
            item.bitmap = LoadSystemIconBitmap(pathW, dc, hImgList);
        }

        if (item.bitmap) {
            items.push_back(std::move(item));
        }
    }

    return items;
}

static std::vector<DockItem> BuildDockItems(ID2D1DeviceContext* dc) {
    if (settings.config.dockMode == 1) return LoadCustomItems(dc);
    return LoadDesktopItems(dc);
}

// ---- 工具函数 ----
void EnsureTaskbarAutoHide() {
    APPBARDATA abd = {};
    abd.cbSize = sizeof(APPBARDATA);
    UINT state = (UINT)SHAppBarMessage(ABM_GETSTATE, &abd);
    if (!(state & ABS_AUTOHIDE)) {
        abd.lParam = ABS_AUTOHIDE;
        SHAppBarMessage(ABM_SETSTATE, &abd);
    }
}

int main() {
	// 隐藏控制台窗口
	HWND consoleWindow = GetConsoleWindow();
	if (consoleWindow != NULL) {
		ShowWindow(consoleWindow, SW_HIDE);
	}

	// 调试模式：取消注释下面的代码以启用控制台显示
	/*
	AllocConsole();
	FILE* fp;
	freopen_s(&fp, "CONOUT$", "w", stdout);
	freopen_s(&fp, "CONOUT$", "w", stderr);
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
	std::locale::global(std::locale(""));
	std::wcout.imbue(std::locale());
	std::cout << "[Main] 控制台初始化完成，编码: UTF-8" << std::endl;
	*/

	// 创建窗口
	int dockW = settings.config.dockWidth;
	int dockH = settings.config.dockHeight;
	if (dockW < 600) dockW = 600;
	if (dockH < 50) dockH = 50;
	std::unique_ptr<Otter::OtterWindow> window = std::make_unique<Otter::OtterWindow>(dockW, dockH, L"Saver_6 Desktop Shell",L"WCE",
		Otter::LAYERED | Otter::TRANSPARENTS | Otter::BORDERLESS);

	if (!window->Create()) return -1;

	// 隐藏Dock窗口在任务栏中的显示
	HWND hwnd = window->GetHwnd();
	LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
	exStyle |= WS_EX_TOOLWINDOW;   // 工具窗口，不显示在任务栏
	exStyle &= ~WS_EX_APPWINDOW;   // 移除应用窗口标志
	SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle);

	EnsureTaskbarAutoHide();
	Otter::WindowUtils::EnableDWMTransparency(window->GetHwnd(), true);
	Otter::WindowUtils::SetWindowBlurBehind(window->GetHwnd(), true);

	SetAutoStart(settings.config.autoStart);
	bool audioRunning = false;
	if (settings.config.enableAudioWave) {
		g_visualizer.Start();
		audioRunning = true;
	}

	// 关闭窗口阴影
	DWMNCRENDERINGPOLICY policy = DWMNCRP_DISABLED;
	DwmSetWindowAttribute(window->GetHwnd(), DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));

	// 拖动控制变量
	bool isDragging = false;
	POINT dragStartCursor = {0, 0};
	POINT dragStartWindow = {0, 0};

	// 创建 Tip 窗口（用于显示悬浮名字和音浪）
	// 位置：根据设置显示在 Dock 上方或下方
	RECT rect;
	GetWindowRect(window->GetHwnd(), &rect);
	int dockX = rect.left;
	int dockY = rect.top;
	int dockHeight = rect.bottom - rect.top;
	int dockWActual = rect.right - rect.left;

	int tipH = settings.config.tipHeight;
	if (tipH < 20) tipH = 20;

	// 根据设置决定位置（tipAtBottom 或 waveAtBottom 任一为 true 则显示在底部）
	bool showAtBottom = settings.config.tipAtBottom || settings.config.waveAtBottom;
	int tipY = showAtBottom ? (dockY + dockHeight + 10) : (dockY - tipH - 10);

	std::unique_ptr<Otter::OtterWindow> tipWindow = std::make_unique<Otter::OtterWindow>(
		dockWActual, tipH, L"Saver_6 Tip Layer", L"WCE_TIP",
		Otter::ALWAYS_ON_TOP | Otter::LAYERED | Otter::TRANSPARENTS | Otter::BORDERLESS | Otter::TOOL_WINDOW);

	if (tipWindow->Create()) {
		// 设置位置
		SetWindowPos(tipWindow->GetHwnd(), HWND_TOPMOST, dockX, tipY, dockWActual, tipH, SWP_NOACTIVATE);
		
		// 启用鼠标穿透（WS_EX_TRANSPARENT）
		LONG_PTR exStyle = GetWindowLongPtr(tipWindow->GetHwnd(), GWL_EXSTYLE);
		SetWindowLongPtr(tipWindow->GetHwnd(), GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT | WS_EX_LAYERED);

		Otter::WindowUtils::EnableDWMTransparency(tipWindow->GetHwnd(), true);
		DwmSetWindowAttribute(tipWindow->GetHwnd(), DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
		
		tipWindow->Show();
	}

	// 初始化2D渲染引擎 (Dock)
	std::unique_ptr<Otter::Graphics2D::Renderer> renderer2D = std::make_unique<Otter::Graphics2D::Renderer>();
	renderer2D->Initialize(window.get());
	renderer2D->EnableTransparency(true, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

	// 初始化2D渲染引擎 (Tip Window)
	std::unique_ptr<Otter::Graphics2D::Renderer> tipRenderer = std::make_unique<Otter::Graphics2D::Renderer>();
	if (tipWindow && tipWindow->GetHwnd()) {
		tipRenderer->Initialize(tipWindow.get());
		tipRenderer->EnableTransparency(true, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
	}

	std::vector<DockItem> dockItems = BuildDockItems(renderer2D->GetDeviceContext());
	bool dockItemsDirty = false;
	bool lastAutoStart = settings.config.autoStart;
	bool lastAudioWave = settings.config.enableAudioWave;
	int lastDockW = dockW;
	int lastDockH = dockH;
	int lastTipH = tipH;

	// ---- Settings Window ----
	std::unique_ptr<Otter::OtterWindow> settingsWindow = std::make_unique<Otter::OtterWindow>(
		600, 600, L"Saver_6 Settings", L"WCE_SETTINGS",
		Otter::WINDOWED | Otter::RESIZABLE
	);
	settingsWindow->Create(); 
	int screenW = GetSystemMetrics(SM_CXSCREEN);
	int screenH = GetSystemMetrics(SM_CYSCREEN);
	settingsWindow->SetPosition((screenW - 600) / 2, (screenH - 600) / 2);
	settingsWindow->SetCloseCallback([&]() {
		settingsWindow->Hide();
		return false;
	});

	std::unique_ptr<Otter::Graphics2D::Renderer> settingsRenderer = std::make_unique<Otter::Graphics2D::Renderer>();
	settingsRenderer->Initialize(settingsWindow.get());

    float settingsScrollY = 0.0f;

	settingsWindow->SetDrawCallback([&](HDC hdc) {
		if (settingsRenderer->BeginFrame()) {
			settingsRenderer->Clear(D2D1::ColorF(1.0f, 1.0f, 1.0f));
			
			gui.Begin(settingsRenderer.get(), gui.mouseX, gui.mouseY, gui.mouseDown, gui.mouseClicked);
            gui.cursorY -= settingsScrollY;
			
			gui.Label(L"Dock 设置", 24.0f);
			
			gui.Checkbox(L"固定位置", &settings.config.fixedPosition);
			if (gui.Button(L"保存当前位置")) {
				RECT r;
				GetWindowRect(window->GetHwnd(), &r);
				settings.config.fixedX = r.left;
				settings.config.fixedY = r.top;
				settings.config.fixedPosition = true;
				settings.Save();
			}
			
            gui.Checkbox(L"开机自启", &settings.config.autoStart);
			if (gui.Button(L"恢复默认")) {
				settings.config = AppConfig();
				settings.Save();
				SetAutoStart(false);
				dockItemsDirty = true;
			}

			gui.Label(L"模式");
			if (gui.Button(L"自动读取桌面")) {
				settings.config.dockMode = 0;
				settings.Save();
				dockItemsDirty = true;
			}
			if (gui.Button(L"自定义链接")) {
				settings.config.dockMode = 1;
				settings.Save();
				dockItemsDirty = true;
			}

			gui.Label(L"外观");
            gui.Label(L"最大图标数");
            float maxIconsF = (float)settings.config.maxIcons;
            gui.Slider(L"数量", &maxIconsF, 1.0f, 50.0f);
            settings.config.maxIcons = (int)maxIconsF;

			gui.Slider(L"图标大小", &settings.config.iconSize, 32.0f, 128.0f);
			gui.Slider(L"图标间距", &settings.config.iconSpacing, 0.0f, 64.0f);
			gui.Slider(L"Dock 缩放", &settings.config.dockScale, 0.5f, 2.0f);

			gui.Label(L"布局");
			float dockWF = (float)settings.config.dockWidth;
			float dockHF = (float)settings.config.dockHeight;
			float tipHF = (float)settings.config.tipHeight;
			gui.Slider(L"Dock 宽度", &dockWF, 600.0f, 2400.0f);
			gui.Slider(L"Dock 高度", &dockHF, 50.0f, 200.0f);
			gui.Slider(L"提示高度", &tipHF, 20.0f, 120.0f);
			settings.config.dockWidth = (int)dockWF;
			settings.config.dockHeight = (int)dockHF;
			settings.config.tipHeight = (int)tipHF;
			
            gui.Label(L"字体");
            if (gui.Button(L"Segoe UI")) settings.config.fontFamily = "Segoe UI";
            if (gui.Button(L"Microsoft YaHei")) settings.config.fontFamily = "Microsoft YaHei";
            if (gui.Button(L"Consolas")) settings.config.fontFamily = "Consolas";

			gui.Label(L"字体大小");
			gui.Slider(L"时间", &settings.config.timeFontSize, 16.0f, 72.0f);
			gui.Slider(L"日期", &settings.config.dateFontSize, 10.0f, 48.0f);
			gui.Slider(L"提示", &settings.config.tipFontSize, 10.0f, 48.0f);

			gui.Label(L"颜色");
			gui.RGBColorPicker(L"Dock 颜色", &settings.config.dockColor.r, &settings.config.dockColor.g, &settings.config.dockColor.b);
			gui.Slider(L"Dock 透明度", &settings.config.dockColor.a, 0.0f, 1.0f);

			gui.RGBColorPicker(L"时间颜色", &settings.config.timeColor.r, &settings.config.timeColor.g, &settings.config.timeColor.b);
			gui.Slider(L"时间透明度", &settings.config.timeColor.a, 0.0f, 1.0f);

			gui.RGBColorPicker(L"日期颜色", &settings.config.dateColor.r, &settings.config.dateColor.g, &settings.config.dateColor.b);
			gui.Slider(L"日期透明度", &settings.config.dateColor.a, 0.0f, 1.0f);

			gui.RGBColorPicker(L"天气颜色", &settings.config.weatherColor.r, &settings.config.weatherColor.g, &settings.config.weatherColor.b);
			gui.Slider(L"天气透明度", &settings.config.weatherColor.a, 0.0f, 1.0f);

			gui.Checkbox(L"启用音波", &settings.config.enableAudioWave);
			if (settings.config.enableAudioWave) {
				 gui.RGBColorPicker(L"音波颜色", &settings.config.waveColor.r, &settings.config.waveColor.g, &settings.config.waveColor.b);
			}

			gui.Label(L"功能");
			gui.Checkbox(L"启用 AFK 模式", &settings.config.afkEnabled);
			if (settings.config.afkEnabled) {
				gui.Slider(L"AFK 超时（秒）", &settings.config.afkTimeout, 1.0f, 30.0f);
			}
			gui.Checkbox(L"允许拖动 Dock", &settings.config.allowDrag);

			gui.Label(L"毛玻璃效果");
			gui.Checkbox(L"启用毛玻璃", &settings.config.enableBlur);
			if (settings.config.enableBlur) {
				gui.Slider(L"模糊强度", &settings.config.blurStrength, 0.0f, 100.0f);
				gui.Slider(L"叠加透明度", &settings.config.blurOpacity, 0.0f, 1.0f);

				// 模糊模式选择
				gui.Label(L"模糊模式");
				const wchar_t* blurModes[] = {L"高斯模糊", L"方向模糊", L"径向模糊", L"缩放模糊", L"方框模糊", L"复合模糊"};
				for (int i = 0; i < 6; i++) {
					if (gui.Button(blurModes[i])) {
						settings.config.blurMode = i;
					}
				}
				std::wstring currentMode = L"当前: ";
				currentMode += blurModes[settings.config.blurMode];
				gui.Label(currentMode);

				// 液态玻璃效果
				gui.Checkbox(L"启用液态玻璃边缘", &settings.config.enableLiquidGlass);
				if (settings.config.enableLiquidGlass) {
					gui.Slider(L"液态玻璃强度", &settings.config.liquidGlassIntensity, 0.0f, 1.0f);
				}
			}

			gui.Label(L"位置设置");
			gui.Checkbox(L"名字气泡显示在底部", &settings.config.tipAtBottom);
			gui.Checkbox(L"音浪显示在底部", &settings.config.waveAtBottom);

			if (gui.Button(L"保存并关闭")) {
				settings.Save();
                SetAutoStart(settings.config.autoStart);
				settingsWindow->Hide();
			}

			if (settings.config.dockMode == 1) {
				gui.Label(L"自定义链接", 20.0f);
				if (gui.Button(L"添加链接")) {
					std::wstring targetPath = OpenTargetDialog(settingsWindow->GetHwnd());
					if (!targetPath.empty()) {
						AppConfig::CustomLink link;
						link.path = WStringToString(targetPath);
						link.name = WStringToString(GetDisplayNameFromPath(targetPath));
						settings.config.customLinks.push_back(link);
						settings.Save();
						dockItemsDirty = true;
					}
				}

				for (size_t i = 0; i < settings.config.customLinks.size(); ++i) {
					auto& link = settings.config.customLinks[i];
					std::wstring nameW = StringToWString(link.name);
					if (nameW.empty()) nameW = StringToWString(link.path);
					gui.Label(nameW);
					if (gui.Button(L"设置目标")) {
						std::wstring targetPath = OpenTargetDialog(settingsWindow->GetHwnd());
						if (!targetPath.empty()) {
							link.path = WStringToString(targetPath);
							if (link.name.empty()) link.name = WStringToString(GetDisplayNameFromPath(targetPath));
							settings.Save();
							dockItemsDirty = true;
						}
					}
					if (gui.Button(L"设置图标")) {
						std::wstring iconPath = OpenFileDialog(settingsWindow->GetHwnd());
						if (!iconPath.empty()) {
							link.iconPath = WStringToString(iconPath);
							settings.Save();
							dockItemsDirty = true;
						}
					}
					if (gui.Button(L"删除")) {
						settings.config.customLinks.erase(settings.config.customLinks.begin() + i);
						settings.Save();
						dockItemsDirty = true;
						break;
					}
				}
			}

			gui.mouseClicked = false; // Reset click
			settingsRenderer->EndFrame();
		}
	});

	settingsWindow->SetMouseCallback([&](const Otter::MouseEvent& e) {
		gui.mouseX = (float)e.x;
		gui.mouseY = (float)e.y;
		gui.mouseDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		if (e.button == 0 && !e.pressed) {
			gui.mouseClicked = true;
		}
        if (e.wheelDelta != 0) {
            settingsScrollY -= (float)e.wheelDelta;
            if (settingsScrollY < 0.0f) settingsScrollY = 0.0f;
        }
		settingsWindow->RequestRedraw();
	});

	// Apply Fixed Position
	if (settings.config.fixedPosition) {
		SetWindowPos(window->GetHwnd(), NULL, settings.config.fixedX, settings.config.fixedY, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	}

	// 弹簧滚动状态
	float scrollOffset = 0.0f;
	float targetOffset = 0.0f;
	float scrollVelocity = 0.0f;

	// 鼠标位置 & 悬浮状态
	float mouseX = -1.0f;
	float mouseY = -1.0f;
	int   hoveredIndex = -1; // 当前悬浮的图标索引

	// 每个图标独立的弹簧缩放（1.0=正常，1.3=悬浮放大）
	std::vector<float> iconScale(dockItems.size(), 1.0f);
	std::vector<float> iconScaleVel(dockItems.size(), 0.0f);

	// AFK 状态
	double afkTimer     = 0.0;   // 当前无鼠标时长（秒）
	float  afkAlpha     = 1.0f;  // 图标区域透明度 (1=正常, 0=AFK隐藏)
	float  afkAlphaVel  = 0.0f;  // 弹簧速度
	bool   mouseInDock  = false;  // 鼠标当前是否在dock上

	// 右键双击检测
	static double lastRightClickTime = 0.0;
	static int rightClickCount = 0;

	// 鼠标回调：滚轮 + 记录鼠标位置 + 点击处理 + 自定义拖动
	window->SetMouseCallback([&](const Otter::MouseEvent& e) {
		mouseX = (float)e.x;
		mouseY = (float)e.y;

		// 鼠标进入dock时重置AFK计时
		float W = (float)renderer2D->GetWidth();
		float H = (float)renderer2D->GetHeight();
		if (mouseX >= 0 && mouseX <= W && mouseY >= 0 && mouseY <= H) {
			mouseInDock = true;
			afkTimer = 0.0;
		}

		// 自定义拖动逻辑（仅在允许拖动时生效）
		if (settings.config.allowDrag) {
			// 中键按下开始拖动
			if (e.button == 2 && e.pressed) {
				isDragging = true;
				GetCursorPos(&dragStartCursor);
				RECT r;
				GetWindowRect(window->GetHwnd(), &r);
				dragStartWindow.x = r.left;
				dragStartWindow.y = r.top;
			}
			// 中键释放停止拖动
			if (e.button == 2 && !e.pressed) {
				isDragging = false;
			}
		} else {
			// 禁止拖动时，确保不会进入拖动状态
			isDragging = false;
		}

		// 处理滚轮
		if (e.wheelDelta != 0) {
			const float scale = settings.config.dockScale;
			const float iconSize = settings.config.iconSize * scale;
			const float padding  = settings.config.iconSpacing * scale;
			float W = (float)renderer2D->GetWidth();
			int visibleCount = std::fmin((int)dockItems.size(), settings.config.maxIcons);
			float totalW = padding + (float)visibleCount * (iconSize + padding);
			float maxScroll = std::fmax(0.0f, totalW - W * 0.75f);
			targetOffset -= e.wheelDelta / 120.0f * (iconSize + padding);
			targetOffset = std::fmax(0.0f, std::fmin(targetOffset, maxScroll));
		}

		// 处理左键点击
		if (e.button == 0 && !e.pressed) { // 左键释放时触发
            int visibleCount = std::fmin((int)dockItems.size(), settings.config.maxIcons);
			if (hoveredIndex >= 0 && hoveredIndex < visibleCount) {
				const auto& item = dockItems[hoveredIndex];
				ShellExecuteW(nullptr, L"open", item.path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
			}
		}

		// 处理右键双击打开设置
		if (e.button == 1 && !e.pressed) { // 右键释放
			double currentTime = GetTickCount() / 1000.0;
			if (currentTime - lastRightClickTime < 0.5) { // 500ms 内双击
				rightClickCount++;
				if (rightClickCount >= 2) {
					settingsWindow->Show();
					rightClickCount = 0;
				}
			} else {
				rightClickCount = 1;
			}
			lastRightClickTime = currentTime;
		}

		// 请求重绘以更新悬浮效果
		window->RequestRedraw();
	});

	// 每帧更新：滚动弹簧 + 图标缩放弹簧 + 悬浮检测
	window->SetUpdateCallback([&](double deltaTime) {
		// 定期更新天气信息（每5分钟一次）
		static double weatherTimer = 0.0;
		weatherTimer += deltaTime;
		if (weatherTimer >= 300.0) {  // 5分钟
			g_weatherInfo.Update();
			weatherTimer = 0.0;
		}

		// 处理拖动（仅在允许拖动时）
		if (settings.config.allowDrag && isDragging) {
			POINT currentCursor;
			GetCursorPos(&currentCursor);
			int deltaX = currentCursor.x - dragStartCursor.x;
			int deltaY = currentCursor.y - dragStartCursor.y;

			int newX = dragStartWindow.x + deltaX;
			int newY = dragStartWindow.y + deltaY;

			SetWindowPos(window->GetHwnd(), HWND_TOPMOST,
				newX, newY, 0, 0,
				SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);

			// 更新固定位置配置
			settings.config.fixedX = newX;
			settings.config.fixedY = newY;
		}

		if (settings.config.autoStart != lastAutoStart) {
			SetAutoStart(settings.config.autoStart);
			lastAutoStart = settings.config.autoStart;
		}
		if (settings.config.enableAudioWave != lastAudioWave) {
			if (settings.config.enableAudioWave) {
				if (!audioRunning) { g_visualizer.Start(); audioRunning = true; }
			} else {
				if (audioRunning) { g_visualizer.Stop(); audioRunning = false; }
			}
			lastAudioWave = settings.config.enableAudioWave;
		}
		int desiredDockW = settings.config.dockWidth;
		int desiredDockH = settings.config.dockHeight;
		int desiredTipH = settings.config.tipHeight;
		if (desiredDockW < 600) desiredDockW = 600;
		if (desiredDockH < 50) desiredDockH = 50;
		if (desiredTipH < 20) desiredTipH = 20;
		if (desiredDockW != lastDockW || desiredDockH != lastDockH) {
			SetWindowPos(window->GetHwnd(), nullptr, 0, 0, desiredDockW, desiredDockH, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
			renderer2D->Resize(desiredDockW, desiredDockH);
			lastDockW = desiredDockW;
			lastDockH = desiredDockH;
		}
		if (desiredTipH != lastTipH) {
			lastTipH = desiredTipH;
		}
		if (dockItemsDirty) {
			dockItems = BuildDockItems(renderer2D->GetDeviceContext());
			dockItemsDirty = false;
			iconScale.assign(dockItems.size(), 1.0f);
			iconScaleVel.assign(dockItems.size(), 0.0f);
			hoveredIndex = -1;
			scrollOffset = 0.0f;
			targetOffset = 0.0f;
		}
		// 同步位置（防止拖动后分离）
		if (tipWindow && tipWindow->GetHwnd()) {
			RECT r;
			GetWindowRect(window->GetHwnd(), &r);
			int tipH = settings.config.tipHeight;
			if (tipH < 20) tipH = 20;

			// 根据设置决定位置
			bool showAtBottom = settings.config.tipAtBottom || settings.config.waveAtBottom;
			int tipY = showAtBottom ? (r.bottom + 10) : (r.top - tipH - 10);

			SetWindowPos(tipWindow->GetHwnd(), HWND_TOPMOST,
				r.left, tipY,
				r.right - r.left, tipH,
				SWP_NOACTIVATE | SWP_NOZORDER);
		}

		// 强制固定位置（禁止拖动时）
		if (!settings.config.allowDrag && settings.config.fixedPosition) {
			static int lastFixedX = settings.config.fixedX;
			static int lastFixedY = settings.config.fixedY;

			RECT r;
			GetWindowRect(window->GetHwnd(), &r);
			int currentX = r.left;
			int currentY = r.top;

			// 只在位置真正改变且偏移超过阈值时才纠正（避免闪烁）
			int deltaX = abs(currentX - settings.config.fixedX);
			int deltaY = abs(currentY - settings.config.fixedY);

			if (deltaX > 5 || deltaY > 5) {
				SetWindowPos(window->GetHwnd(), HWND_TOPMOST,
					settings.config.fixedX, settings.config.fixedY,
					0, 0,
					SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
				lastFixedX = settings.config.fixedX;
				lastFixedY = settings.config.fixedY;
			}
		}

		float dt = (float)std::fmin(deltaTime, 0.05);

		// ---- AFK 计时 & 弹簧透明度 ----
		{
			// 检测鼠标是否仍在dock窗口内（通过Win32，防止WM_MOUSEMOVE不连续）
			POINT cursor;
			GetCursorPos(&cursor);
			RECT dockRect;
			GetWindowRect(window->GetHwnd(), &dockRect);
			bool cursorInDock = PtInRect(&dockRect, cursor);

			if (cursorInDock) {
				mouseInDock = true;
				afkTimer = 0.0;
			} else {
				mouseInDock = false;
				if (settings.config.afkEnabled) {
					afkTimer += deltaTime;
				}
			}

			// 弹簧驱动 afkAlpha
			float afkTarget = (settings.config.afkEnabled && afkTimer >= (double)settings.config.afkTimeout)
				? 0.0f : 1.0f;
			const float afkStiff = 80.0f;
			const float afkDamp  = 14.0f;
			float afkForce = (afkTarget - afkAlpha) * afkStiff;
			afkAlphaVel += afkForce * dt;
			afkAlphaVel *= std::fmax(0.0f, 1.0f - afkDamp * dt);
			afkAlpha += afkAlphaVel * dt;
			afkAlpha = std::fmax(0.0f, std::fmin(1.0f, afkAlpha));
		}

		const float scale = settings.config.dockScale;
		const float iconSize = settings.config.iconSize * scale;
		const float padding  = settings.config.iconSpacing * scale;
		float W = (float)renderer2D->GetWidth();
		float iconAreaW = W * 0.75f;

		// 滚动弹簧
		{
			const float stiffness = 300.0f;
			const float damping   = 22.0f;
			float force = (targetOffset - scrollOffset) * stiffness;
			scrollVelocity += force * dt;
			scrollVelocity *= std::fmax(0.0f, 1.0f - damping * dt);
			scrollOffset += scrollVelocity * dt;
			if (std::fabs(scrollVelocity) < 0.5f && std::fabs(targetOffset - scrollOffset) < 0.5f) {
				scrollOffset = targetOffset;
				scrollVelocity = 0.0f;
			}
		}

		// 检测悬浮图标
		hoveredIndex = -1;
        int visibleCount = std::fmin((int)dockItems.size(), settings.config.maxIcons);
		float x = padding - scrollOffset;
		for (int i = 0; i < visibleCount; ++i) {
			float H = (float)renderer2D->GetHeight();
			float iconY = (H - iconSize) / 2.0f;
			if (x + iconSize >= padding && x <= iconAreaW - padding) {
				if (mouseX >= x && mouseX <= x + iconSize &&
					mouseY >= iconY && mouseY <= iconY + iconSize) {
					hoveredIndex = i;
				}
			}
			x += iconSize + padding;
		}

		// 图标缩放弹簧（每个独立）
		const float scaleStiff  = 400.0f;
		const float scaleDamp   = 28.0f;
		const float scaleTarget = 1.35f;
		if ((int)iconScale.size() != (int)dockItems.size()) {
			iconScale.assign(dockItems.size(), 1.0f);
			iconScaleVel.assign(dockItems.size(), 0.0f);
		}
		for (int i = 0; i < visibleCount; ++i) {
			float target = (i == hoveredIndex) ? scaleTarget : 1.0f;
			float force = (target - iconScale[i]) * scaleStiff;
			iconScaleVel[i] += force * dt;
			iconScaleVel[i] *= std::fmax(0.0f, 1.0f - scaleDamp * dt);
			iconScale[i] += iconScaleVel[i] * dt;
			if (std::fabs(iconScaleVel[i]) < 0.001f && std::fabs(target - iconScale[i]) < 0.001f) {
				iconScale[i] = target;
				iconScaleVel[i] = 0.0f;
			}
		}
	});

	// 毛玻璃效果相关
	ComPtr<ID2D1Bitmap> capturedBackground;
	ComPtr<ID2D1Effect> gaussianBlurEffect;
	ComPtr<ID2D1Effect> directionalBlurEffect;
	ComPtr<ID2D1Effect> morphologyEffect;
	ComPtr<ID2D1Effect> compositeEffect;
	ComPtr<ID2D1Effect> displacementEffect;
	ComPtr<ID2D1Effect> turbulenceEffect;
	ComPtr<ID2D1Effect> softBlurEffect;
	ComPtr<ID2D1Effect> specularLightingEffect;
	static double lastBlurUpdate = 0.0;
	const double blurUpdateInterval = 1.0 / 30.0; // 30fps

	window->SetDrawCallback([&](HDC hdc) {
		if (renderer2D->BeginFrame()) {
			float W = (float)renderer2D->GetWidth();
			float H = (float)renderer2D->GetHeight();

			renderer2D->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
			const float scale = settings.config.dockScale;

			ID2D1DeviceContext* dc = renderer2D->GetDeviceContext();
			if (dc) {
				// 获取当前时间
				double currentTime = GetTickCount() / 1000.0;

				// 每隔 1/30 秒更新一次背景截图（仅在启用毛玻璃时）
				if (settings.config.enableBlur && currentTime - lastBlurUpdate >= blurUpdateInterval) {
					lastBlurUpdate = currentTime;

					// 获取窗口在屏幕上的位置
					RECT windowRect;
					GetWindowRect(window->GetHwnd(), &windowRect);
					int width = windowRect.right - windowRect.left;
					int height = windowRect.bottom - windowRect.top;

					// 临时隐藏窗口以截取背景
					LONG_PTR exStyle = GetWindowLongPtr(window->GetHwnd(), GWL_EXSTYLE);
					SetWindowLongPtr(window->GetHwnd(), GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);

					// 截取屏幕
					HDC screenDC = GetDC(NULL);
					HDC memDC = CreateCompatibleDC(screenDC);
					HBITMAP hBitmap = CreateCompatibleBitmap(screenDC, width, height);
					HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, hBitmap);
					BitBlt(memDC, 0, 0, width, height, screenDC, windowRect.left, windowRect.top, SRCCOPY);

					// 恢复窗口
					SetWindowLongPtr(window->GetHwnd(), GWL_EXSTYLE, exStyle);

					// 转换为 D2D Bitmap
					ComPtr<IWICImagingFactory> wicFactory;
					HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));

					if (SUCCEEDED(hr) && wicFactory) {
						ComPtr<IWICBitmap> wicBitmap;
						hr = wicFactory->CreateBitmapFromHBITMAP(hBitmap, NULL, WICBitmapUseAlpha, &wicBitmap);

						if (SUCCEEDED(hr) && wicBitmap) {
							D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
								D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

							dc->CreateBitmapFromWicBitmap(wicBitmap.Get(), &props, &capturedBackground);
						}
					}

					SelectObject(memDC, oldBitmap);
					DeleteObject(hBitmap);
					DeleteDC(memDC);
					ReleaseDC(NULL, screenDC);
				}

				// 绘制模糊背景（如果启用且有背景）- 使用圆角矩形裁剪
				if (settings.config.enableBlur && capturedBackground) {
					// 创建圆角矩形几何
					ComPtr<ID2D1Factory> factory;
					dc->GetFactory(&factory);

					ComPtr<ID2D1RoundedRectangleGeometry> roundedRectGeometry;
					D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(
						D2D1::RectF(0, 0, W, H),
						64.0f, 64.0f
					);
					factory->CreateRoundedRectangleGeometry(roundedRect, &roundedRectGeometry);

					// 使用几何作为裁剪区域
					if (roundedRectGeometry) {
						dc->PushLayer(
							D2D1::LayerParameters(
								D2D1::InfiniteRect(),
								roundedRectGeometry.Get()
							),
							nullptr
						);

						// 根据模糊模式选择不同的效果
						ComPtr<ID2D1Effect> blurEffect;

						switch (settings.config.blurMode) {
						case 0: // 高斯模糊
							if (!gaussianBlurEffect) {
								dc->CreateEffect(CLSID_D2D1GaussianBlur, &gaussianBlurEffect);
							}
							if (gaussianBlurEffect) {
								gaussianBlurEffect->SetInput(0, capturedBackground.Get());
								gaussianBlurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength);
								blurEffect = gaussianBlurEffect;
							}
							break;

						case 1: // 方向模糊
							if (!directionalBlurEffect) {
								dc->CreateEffect(CLSID_D2D1DirectionalBlur, &directionalBlurEffect);
							}
							if (directionalBlurEffect) {
								directionalBlurEffect->SetInput(0, capturedBackground.Get());
								directionalBlurEffect->SetValue(D2D1_DIRECTIONALBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength);
								directionalBlurEffect->SetValue(D2D1_DIRECTIONALBLUR_PROP_ANGLE, 0.0f); // 水平方向
								blurEffect = directionalBlurEffect;
							}
							break;

						case 2: // 径向模糊（使用高斯模糊 + 变换模拟）
							if (!gaussianBlurEffect) {
								dc->CreateEffect(CLSID_D2D1GaussianBlur, &gaussianBlurEffect);
							}
							if (gaussianBlurEffect) {
								gaussianBlurEffect->SetInput(0, capturedBackground.Get());
								gaussianBlurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength * 0.8f);
								blurEffect = gaussianBlurEffect;
							}
							break;

						case 3: // 缩放模糊（使用缩放 + 高斯模糊）
							if (!gaussianBlurEffect) {
								dc->CreateEffect(CLSID_D2D1GaussianBlur, &gaussianBlurEffect);
							}
							if (gaussianBlurEffect) {
								gaussianBlurEffect->SetInput(0, capturedBackground.Get());
								gaussianBlurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength * 1.2f);
								blurEffect = gaussianBlurEffect;
							}
							break;

						case 4: // 方框模糊（使用形态学效果模拟）
							if (!morphologyEffect) {
								dc->CreateEffect(CLSID_D2D1Morphology, &morphologyEffect);
							}
							if (morphologyEffect) {
								morphologyEffect->SetInput(0, capturedBackground.Get());
								morphologyEffect->SetValue(D2D1_MORPHOLOGY_PROP_MODE, D2D1_MORPHOLOGY_MODE_DILATE);
								int radius = (int)(settings.config.blurStrength / 5.0f);
								if (radius < 1) radius = 1;
								morphologyEffect->SetValue(D2D1_MORPHOLOGY_PROP_WIDTH, radius);
								morphologyEffect->SetValue(D2D1_MORPHOLOGY_PROP_HEIGHT, radius);
								blurEffect = morphologyEffect;
							}
							break;

						case 5: // 复合模糊（高斯 + 方向）
							if (!gaussianBlurEffect) {
								dc->CreateEffect(CLSID_D2D1GaussianBlur, &gaussianBlurEffect);
							}
							if (!directionalBlurEffect) {
								dc->CreateEffect(CLSID_D2D1DirectionalBlur, &directionalBlurEffect);
							}
							if (!compositeEffect) {
								dc->CreateEffect(CLSID_D2D1Composite, &compositeEffect);
							}
							if (gaussianBlurEffect && directionalBlurEffect && compositeEffect) {
								gaussianBlurEffect->SetInput(0, capturedBackground.Get());
								gaussianBlurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength * 0.6f);

								directionalBlurEffect->SetInput(0, capturedBackground.Get());
								directionalBlurEffect->SetValue(D2D1_DIRECTIONALBLUR_PROP_STANDARD_DEVIATION, settings.config.blurStrength * 0.4f);
								directionalBlurEffect->SetValue(D2D1_DIRECTIONALBLUR_PROP_ANGLE, 45.0f);

								ComPtr<ID2D1Image> gaussianOutput;
								ComPtr<ID2D1Image> directionalOutput;
								gaussianBlurEffect->GetOutput(&gaussianOutput);
								directionalBlurEffect->GetOutput(&directionalOutput);

								compositeEffect->SetInput(0, gaussianOutput.Get());
								compositeEffect->SetInput(1, directionalOutput.Get());
								compositeEffect->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_SOURCE_OVER);
								blurEffect = compositeEffect;
							}
							break;
						}

						// 绘制模糊效果
						if (blurEffect) {
							dc->DrawImage(blurEffect.Get(), D2D1::Point2F(0, 0));
						}

						// 液态玻璃边缘效果 - 反射+折射+动态变形
						if (settings.config.enableLiquidGlass) {
							// 步骤1: 创建湍流效果（分形噪声）
							if (!turbulenceEffect) {
								dc->CreateEffect(CLSID_D2D1Turbulence, &turbulenceEffect);
							}
							if (!softBlurEffect) {
								dc->CreateEffect(CLSID_D2D1GaussianBlur, &softBlurEffect);
							}
							if (!specularLightingEffect) {
								dc->CreateEffect(CLSID_D2D1PointSpecular, &specularLightingEffect);
							}
							if (!displacementEffect) {
								dc->CreateEffect(CLSID_D2D1DisplacementMap, &displacementEffect);
							}

							if (turbulenceEffect && softBlurEffect && specularLightingEffect && displacementEffect) {
								// 动态时间参数
								float time = (float)GetTickCount() / 1000.0f;
								D2D1_VECTOR_2F offset = D2D1::Vector2F(
									sinf(time * 0.5f) * 2.0f,
									cosf(time * 0.3f) * 2.0f
								);

								// 步骤1: 生成分形噪声（模拟液体不规则性）
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_BASE_FREQUENCY, D2D1::Vector2F(0.001f, 0.004f));
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_NUM_OCTAVES, 1);
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_SEED, 17);
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_NOISE, D2D1_TURBULENCE_NOISE_FRACTAL_SUM);
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_STITCHABLE, FALSE);
								turbulenceEffect->SetValue(D2D1_TURBULENCE_PROP_OFFSET, offset);

								// 步骤2: 高斯模糊软化边缘
								ComPtr<ID2D1Image> turbulenceOutput;
								turbulenceEffect->GetOutput(&turbulenceOutput);
								softBlurEffect->SetInput(0, turbulenceOutput.Get());
								softBlurEffect->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 3.0f);

								// 步骤3: 镜面反射光照效果（创建玻璃质感）
								ComPtr<ID2D1Image> softMapOutput;
								softBlurEffect->GetOutput(&softMapOutput);
								specularLightingEffect->SetInput(0, softMapOutput.Get());
								specularLightingEffect->SetValue(D2D1_POINTSPECULAR_PROP_LIGHT_POSITION, D2D1::Vector3F(-200.0f, -200.0f, 300.0f));
								specularLightingEffect->SetValue(D2D1_POINTSPECULAR_PROP_SPECULAR_EXPONENT, 100.0f);
								specularLightingEffect->SetValue(D2D1_POINTSPECULAR_PROP_SPECULAR_CONSTANT, 1.0f);
								specularLightingEffect->SetValue(D2D1_POINTSPECULAR_PROP_SURFACE_SCALE, 5.0f * settings.config.liquidGlassIntensity);

								// 步骤4: 位移映射实现液态扭曲 - 使用原始背景或模糊效果
								ComPtr<ID2D1Image> sourceImage;
								if (blurEffect) {
									blurEffect->GetOutput(&sourceImage);
								} else {
									sourceImage = capturedBackground;
								}

								displacementEffect->SetInput(0, sourceImage.Get());
								displacementEffect->SetInput(1, softMapOutput.Get());
								displacementEffect->SetValue(D2D1_DISPLACEMENTMAP_PROP_SCALE, 100.0f * settings.config.liquidGlassIntensity);
								displacementEffect->SetValue(D2D1_DISPLACEMENTMAP_PROP_X_CHANNEL_SELECT, D2D1_CHANNEL_SELECTOR_R);
								displacementEffect->SetValue(D2D1_DISPLACEMENTMAP_PROP_Y_CHANNEL_SELECT, D2D1_CHANNEL_SELECTOR_G);

								// 步骤5: 合成镜面反射和扭曲效果
								if (!compositeEffect) {
									dc->CreateEffect(CLSID_D2D1Composite, &compositeEffect);
								}
								if (compositeEffect) {
									ComPtr<ID2D1Image> displacementOutput;
									displacementEffect->GetOutput(&displacementOutput);
									ComPtr<ID2D1Image> specularOutput;
									specularLightingEffect->GetOutput(&specularOutput);

									compositeEffect->SetInput(0, displacementOutput.Get());
									compositeEffect->SetInput(1, specularOutput.Get());
									compositeEffect->SetValue(D2D1_COMPOSITE_PROP_MODE, D2D1_COMPOSITE_MODE_SOURCE_OVER);

									// 创建边缘遮罩 - 只在边缘应用液态玻璃效果
									ComPtr<ID2D1PathGeometry> edgeMaskGeometry;
									factory->CreatePathGeometry(&edgeMaskGeometry);

									ComPtr<ID2D1GeometrySink> sink;
									if (SUCCEEDED(edgeMaskGeometry->Open(&sink))) {
										// 边缘宽度随强度增加，最大可以填满整个 dock
										float maxEdgeWidth = std::fmin(W, H) / 2.0f; // 最大宽度为窗口最小边的一半
										float edgeWidth = maxEdgeWidth * (1.0f - settings.config.liquidGlassIntensity);

										// 创建外部路径
										sink->BeginFigure(D2D1::Point2F(64.0f, 0), D2D1_FIGURE_BEGIN_FILLED);
										sink->AddLine(D2D1::Point2F(W - 64.0f, 0));
										sink->AddArc(D2D1::ArcSegment(
											D2D1::Point2F(W, 64.0f),
											D2D1::SizeF(64.0f, 64.0f),
											0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
											D2D1_ARC_SIZE_SMALL
										));
										sink->AddLine(D2D1::Point2F(W, H - 64.0f));
										sink->AddArc(D2D1::ArcSegment(
											D2D1::Point2F(W - 64.0f, H),
											D2D1::SizeF(64.0f, 64.0f),
											0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
											D2D1_ARC_SIZE_SMALL
										));
										sink->AddLine(D2D1::Point2F(64.0f, H));
										sink->AddArc(D2D1::ArcSegment(
											D2D1::Point2F(0, H - 64.0f),
											D2D1::SizeF(64.0f, 64.0f),
											0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
											D2D1_ARC_SIZE_SMALL
										));
										sink->AddLine(D2D1::Point2F(0, 64.0f));
										sink->AddArc(D2D1::ArcSegment(
											D2D1::Point2F(64.0f, 0),
											D2D1::SizeF(64.0f, 64.0f),
											0, D2D1_SWEEP_DIRECTION_CLOCKWISE,
											D2D1_ARC_SIZE_SMALL
										));
										sink->EndFigure(D2D1_FIGURE_END_CLOSED);

										// 创建内部路径（作为孔）
										float ir = 64.0f - edgeWidth;
										if (ir > 0) {
											sink->BeginFigure(D2D1::Point2F(edgeWidth + ir, edgeWidth), D2D1_FIGURE_BEGIN_FILLED);
											sink->AddArc(D2D1::ArcSegment(
												D2D1::Point2F(edgeWidth, edgeWidth + ir),
												D2D1::SizeF(ir, ir),
												0, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
												D2D1_ARC_SIZE_SMALL
											));
											sink->AddLine(D2D1::Point2F(edgeWidth, H - edgeWidth - ir));
											sink->AddArc(D2D1::ArcSegment(
												D2D1::Point2F(edgeWidth + ir, H - edgeWidth),
												D2D1::SizeF(ir, ir),
												0, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
												D2D1_ARC_SIZE_SMALL
											));
											sink->AddLine(D2D1::Point2F(W - edgeWidth - ir, H - edgeWidth));
											sink->AddArc(D2D1::ArcSegment(
												D2D1::Point2F(W - edgeWidth, H - edgeWidth - ir),
												D2D1::SizeF(ir, ir),
												0, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
												D2D1_ARC_SIZE_SMALL
											));
											sink->AddLine(D2D1::Point2F(W - edgeWidth, edgeWidth + ir));
											sink->AddArc(D2D1::ArcSegment(
												D2D1::Point2F(W - edgeWidth - ir, edgeWidth),
												D2D1::SizeF(ir, ir),
												0, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
												D2D1_ARC_SIZE_SMALL
											));
											sink->EndFigure(D2D1_FIGURE_END_CLOSED);
										}

										sink->Close();
									}

									// 使用边缘遮罩绘制液态玻璃效果
									if (edgeMaskGeometry) {
										dc->PushLayer(
											D2D1::LayerParameters(
												D2D1::InfiniteRect(),
												edgeMaskGeometry.Get(),
												D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
												D2D1::IdentityMatrix(),
												settings.config.liquidGlassIntensity
											),
											nullptr
										);

										ComPtr<ID2D1Image> compositeOutput;
										compositeEffect->GetOutput(&compositeOutput);
										dc->DrawImage(compositeOutput.Get(), D2D1::Point2F(0, 0));

										dc->PopLayer();
									}
								}
							}
						}

						dc->PopLayer();
					}
				}

				// 绘制半透明颜色叠加层
				float overlayAlpha = settings.config.enableBlur ? settings.config.blurOpacity : settings.config.dockColor.a;
				renderer2D->FillRoundedRect(0.0f, 0.0f, W, H,
					64.0f, D2D1::ColorF(settings.config.dockColor.r, settings.config.dockColor.g, settings.config.dockColor.b, overlayAlpha));

				const float iconSize  = settings.config.iconSize * scale;
				const float padding   = settings.config.iconSpacing * scale;
				const float iconY     = (H - iconSize) / 2.0f;
				const float iconAreaW = W * 0.75f;
				const float fadeW     = iconSize + padding;

				// 图标区域裁剪和绘制（带 AFK 透明度）
				dc->PushAxisAlignedClip(
					D2D1::RectF(padding, 0.0f, iconAreaW - padding, H),
					D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

                int visibleCount = std::fmin((int)dockItems.size(), settings.config.maxIcons);
				float totalW = padding + (float)visibleCount * (iconSize + padding);
				bool hasLeft  = scrollOffset > 1.0f;
				bool hasRight = scrollOffset < totalW - iconAreaW - 1.0f;

				float x = padding - scrollOffset;
				for (int i = 0; i < visibleCount; ++i) {
					const auto& item = dockItems[i];
					float s = (i < (int)iconScale.size()) ? iconScale[i] : 1.0f;
					float drawSize = iconSize * s;
					float drawX = x - (drawSize - iconSize) * 0.5f; // 居中放大
					float drawY = iconY - (drawSize - iconSize);     // 向上放大

					if (x + iconSize < padding) { x += iconSize + padding; continue; }
					if (x > iconAreaW - padding) break;

					float centerX = x + iconSize * 0.5f;
					float opacity = 1.0f;
					if (hasLeft) {
						float d = centerX - padding;
						if (d < fadeW) opacity = std::fmin(opacity, d / fadeW);
					}
					if (hasRight) {
						float d = (iconAreaW - padding) - centerX;
						if (d < fadeW) opacity = std::fmin(opacity, d / fadeW);
					}
					opacity = std::fmax(0.0f, std::fmin(1.0f, opacity));

					// 应用 AFK 透明度
					opacity *= afkAlpha;

					if (item.bitmap && opacity > 0.01f) {
						D2D1_RECT_F destRect = D2D1::RectF(drawX, drawY, drawX + drawSize, drawY + drawSize);
						dc->DrawBitmap(item.bitmap.Get(), destRect,
							opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
					}
					x += iconSize + padding;
				}

				dc->PopAxisAlignedClip();

				// 时间和日期显示（AFK 时居中，正常时在右侧）
				SYSTEMTIME st;
				GetLocalTime(&st);
				wchar_t timeBuf[32], dateBuf[32];
				swprintf_s(timeBuf, L"%02d:%02d", st.wHour, st.wMinute);
				swprintf_s(dateBuf, L"%d/%d", st.wMonth, st.wDay);

                std::wstring fontName = StringToWString(settings.config.fontFamily);
                if (fontName.empty()) fontName = L"Segoe UI";

				// 根据 AFK 状态插值计算时间显示位置
				// afkAlpha=1 (正常): 右侧 75%-100%
				// afkAlpha=0 (AFK):  居中 0%-100%
				float normalX = W * 0.75f;
				float normalW = W * 0.25f;
				float afkX = 0.0f;
				float afkW = W;

				float timeX = normalX * afkAlpha + afkX * (1.0f - afkAlpha);
				float timeW = normalW * afkAlpha + afkW * (1.0f - afkAlpha);

				// 时间：加粗，大字体
				renderer2D->DrawTextLayout(
					timeBuf,
					timeX, 0,
					timeW, H * 0.65f,
					D2D1::ColorF(settings.config.timeColor.r, settings.config.timeColor.g, settings.config.timeColor.b, settings.config.timeColor.a),
					fontName.c_str(), settings.config.timeFontSize * scale,
					DWRITE_FONT_WEIGHT_BOLD,
					DWRITE_FONT_STYLE_NORMAL,
					DWRITE_TEXT_ALIGNMENT_CENTER,
					DWRITE_PARAGRAPH_ALIGNMENT_CENTER
				);

				// 日期：小字体，位于时间下方
				renderer2D->DrawTextLayout(
					dateBuf,
					timeX, H * 0.55f,
					timeW, H * 0.45f,
					D2D1::ColorF(settings.config.dateColor.r, settings.config.dateColor.g, settings.config.dateColor.b, settings.config.dateColor.a),
					fontName.c_str(), settings.config.dateFontSize * scale,
					DWRITE_FONT_WEIGHT_NORMAL,
					DWRITE_FONT_STYLE_NORMAL,
					DWRITE_TEXT_ALIGNMENT_CENTER,
					DWRITE_PARAGRAPH_ALIGNMENT_NEAR
				);

				// AFK 模式下在左侧显示天气信息（淡入效果）
				if (afkAlpha < 0.5f) {
					float infoAlpha = 1.0f - afkAlpha * 2.0f; // afkAlpha 0.5->0 时，infoAlpha 0->1
					infoAlpha = std::fmax(0.0f, std::fmin(1.0f, infoAlpha));

					if (infoAlpha > 0.01f) {
						// 靠近左边缘
						float weatherX = padding;
						float iconSize = 64.0f * scale;
						float textX = weatherX + iconSize + 16.0f * scale;
						float textW = 150.0f * scale;
						float weatherY = (H - iconSize) / 2.0f;

						// 线程安全获取天气数据
						std::wstring weatherIcon = g_weatherInfo.GetIcon();
						std::wstring weatherTemp = g_weatherInfo.GetTemperature();
						std::wstring weatherCond = g_weatherInfo.GetCondition();
						std::wstring weatherLoc = g_weatherInfo.GetLocation();

						// 天气图标（大号，左侧）
						renderer2D->DrawTextLayout(
							weatherIcon,
							weatherX, weatherY,
							iconSize, iconSize,
							D2D1::ColorF(settings.config.weatherColor.r, settings.config.weatherColor.g, settings.config.weatherColor.b, settings.config.weatherColor.a * infoAlpha),
							fontName.c_str(), 48.0f * scale,
							DWRITE_FONT_WEIGHT_NORMAL,
							DWRITE_FONT_STYLE_NORMAL,
							DWRITE_TEXT_ALIGNMENT_CENTER,
							DWRITE_PARAGRAPH_ALIGNMENT_CENTER
						);

						// 温度（图标右侧，上方）
						float textY = weatherY + 8.0f * scale;
						renderer2D->DrawTextLayout(
							weatherTemp,
							textX, textY,
							textW, 28.0f * scale,
							D2D1::ColorF(settings.config.weatherColor.r, settings.config.weatherColor.g, settings.config.weatherColor.b, settings.config.weatherColor.a * infoAlpha),
							fontName.c_str(), 22.0f * scale,
							DWRITE_FONT_WEIGHT_BOLD,
							DWRITE_FONT_STYLE_NORMAL,
							DWRITE_TEXT_ALIGNMENT_LEADING,
							DWRITE_PARAGRAPH_ALIGNMENT_CENTER
						);

						// 天气状况（温度下方）
						textY += 28.0f * scale;
						renderer2D->DrawTextLayout(
							weatherCond,
							textX, textY,
							textW, 18.0f * scale,
							D2D1::ColorF(settings.config.weatherColor.r, settings.config.weatherColor.g, settings.config.weatherColor.b, settings.config.weatherColor.a * 0.85f * infoAlpha),
							fontName.c_str(), 13.0f * scale,
							DWRITE_FONT_WEIGHT_NORMAL,
							DWRITE_FONT_STYLE_NORMAL,
							DWRITE_TEXT_ALIGNMENT_LEADING,
							DWRITE_PARAGRAPH_ALIGNMENT_CENTER
						);

						// 城市（天气状况下方）
						textY += 18.0f * scale;
						renderer2D->DrawTextLayout(
							weatherLoc,
							textX, textY,
							textW, 16.0f * scale,
							D2D1::ColorF(settings.config.weatherColor.r, settings.config.weatherColor.g, settings.config.weatherColor.b, settings.config.weatherColor.a * 0.75f * infoAlpha),
							fontName.c_str(), 11.0f * scale,
							DWRITE_FONT_WEIGHT_NORMAL,
							DWRITE_FONT_STYLE_NORMAL,
							DWRITE_TEXT_ALIGNMENT_LEADING,
							DWRITE_PARAGRAPH_ALIGNMENT_CENTER
						);
					}
				}

				// 2. 绘制图标名称 (底部，带淡出效果)
				// 已将名字显示移至顶部悬浮窗口
				/*
				if (hoveredIndex >= 0 && hoveredIndex < (int)dockItems.size()) {
					const auto& item = dockItems[hoveredIndex];

					ID2D1DeviceContext* dc = renderer2D->GetDeviceContext();

					// 创建图层和蒙版画刷
					ComPtr<ID2D1Layer> layer;
					dc->CreateLayer(&layer);

					ComPtr<ID2D1GradientStopCollection> stops;
					D2D1_GRADIENT_STOP gradientStops[] = {
						{ 0.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f) },
						{ 0.1f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f) },
						{ 0.9f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f) },
						{ 1.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f) }
					};
					dc->CreateGradientStopCollection(gradientStops, 4, &stops);

					ComPtr<ID2D1LinearGradientBrush> maskBrush;
					dc->CreateLinearGradientBrush(
						D2D1::LinearGradientBrushProperties(
							D2D1::Point2F(textAreaX, 0),
							D2D1::Point2F(textAreaX + textAreaW, 0)
						),
						stops.Get(),
						&maskBrush
					);

					// 应用图层蒙版
					D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters();
					layerParams.contentBounds = D2D1::RectF(textAreaX, 0, textAreaX + textAreaW, H);
					layerParams.opacityBrush = maskBrush.Get();

					dc->PushLayer(layerParams, layer.Get());

					// 绘制文字（底部对齐，不换行）
					renderer2D->DrawTextLayout(
						item.name,
						textAreaX, 0,
						textAreaW, H - 4.0f, // 留一点底部边距
						D2D1::ColorF(0.2f, 0.2f, 0.2f, 1.0f),
						L"Segoe UI", 14.0f,
						DWRITE_FONT_WEIGHT_NORMAL,
						DWRITE_FONT_STYLE_NORMAL,
						DWRITE_TEXT_ALIGNMENT_CENTER,
						DWRITE_PARAGRAPH_ALIGNMENT_FAR, // 底部对齐
						DWRITE_WORD_WRAPPING_NO_WRAP
					);

					dc->PopLayer();
				}
				*/
			}

			renderer2D->EndFrame();
		}

		// 绘制顶部 Tip Window
		if (tipWindow && tipWindow->GetHwnd() && tipRenderer->BeginFrame()) {
			float tW = (float)tipRenderer->GetWidth();
			float tH = (float)tipRenderer->GetHeight();
			tipRenderer->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
			const float scale = settings.config.dockScale;
			std::wstring tipFontName = StringToWString(settings.config.fontFamily);
			if (tipFontName.empty()) tipFontName = L"Segoe UI";

			// 绘制音频频谱 (可视化)
			if (settings.config.enableAudioWave) {
				std::vector<float> spectrum = g_visualizer.GetSpectrum();
				if (!spectrum.empty()) {
				// 镜像显示：中间低频，两边高频
				// 只取前 70% 的频段
				size_t drawCount = (size_t)(spectrum.size() * 0.7f);

				if (drawCount > 0) {
					// 计算中心点
					float centerX = tW * 0.5f;

					// 计算每个条的宽度，使得所有条正好铺满一半屏幕（单侧）
					// 总宽度 = tW，半宽 = tW / 2
					float barWidth = (tW * 0.5f) / (float)drawCount;

					for (size_t i = 0; i < drawCount; ++i) {
						float val = spectrum[i];
						// 简单的阈值和缩放
						if (val > 0.05f) { // 噪音门限
							float h = val * tH * 0.8f; // 最大高度 80%

							// 根据 waveAtBottom 设置决定 Y 坐标
							// 顶部显示：从底部向上生长 (y = tH - h)
							// 底部显示：从顶部向下生长 (y = 0)
							float y = settings.config.waveAtBottom ? 0.0f : (tH - h);

							// 颜色：使用配置中的波浪颜色，亮度随幅值变化
							float wr = settings.config.waveColor.r;
							float wg = settings.config.waveColor.g;
							float wb = settings.config.waveColor.b;
							float wa = settings.config.waveColor.a;
							D2D1_COLOR_F color = D2D1::ColorF(wr, wg, wb, wa * (0.6f + val * 0.4f));

							float w = std::fmax(0.5f, barWidth - 1.0f); // 留出一点间隙

							// 右侧条 (从中心向右延伸)
							float xRight = centerX + i * barWidth;
							tipRenderer->FillRoundedRect(xRight, y, w, h, 1.0f, color);

							// 左侧条 (从中心向左延伸)
							// i=0 时，左侧应该紧挨着中心线左侧
							float xLeft = centerX - (i + 1) * barWidth;
							tipRenderer->FillRoundedRect(xLeft + 1.0f, y, w, h, 1.0f, color);
						}
					}
				}
			}
			}

			if (hoveredIndex >= 0 && hoveredIndex < (int)dockItems.size()) {
				const auto& item = dockItems[hoveredIndex];
				
				// 计算图标在屏幕上的水平中心位置
				const float iconSize = settings.config.iconSize * scale;
				const float padding = settings.config.iconSpacing * scale;
				float hx = padding - scrollOffset + hoveredIndex * (iconSize + padding) + iconSize * 0.5f;

				// 气泡参数
				const float bubbleH = settings.config.tipFontSize * scale + 18.0f * scale;
				const float bubblePadX = 16.0f;
				const float fontSize = settings.config.tipFontSize * scale;
				
				// 动态计算文字宽度
				// 注意：这里需要确保 MeasureText 可用，或使用 IDWriteTextLayout 测量
				// 暂时使用近似估算 + MeasureText
				
				D2D1_SIZE_F size = tipRenderer->MeasureText(item.name, 1000.0f, bubbleH, nullptr);
				// 如果 MeasureText 未正确实现（可能 Otter2D 封装有差异），这里 fallback 到 layout 测量
				// 但根据之前的 Otter2D.h，MeasureText 是存在的。
				// 如果 MeasureText 返回 0，则手动估算
				if (size.width <= 1.0f) {
					size.width = (float)item.name.size() * 8.0f; 
				}

				float textW = size.width;
				float bubbleW = textW + bubblePadX * 2.0f;
				float bubbleX = hx - bubbleW * 0.5f;
				float bubbleY = (tH - bubbleH) / 2.0f;

				// 限制在窗口内
				bubbleX = std::fmax(4.0f, std::fmin(bubbleX, tW - bubbleW - 4.0f));

				// 绘制半透明黑色背景
				tipRenderer->FillRoundedRect(bubbleX, bubbleY, bubbleW, bubbleH,
					bubbleH / 2.0f, D2D1::ColorF(0.1f, 0.1f, 0.1f, 0.85f));

				// 绘制文字
				tipRenderer->DrawText(item.name,
					bubbleX, bubbleY + (bubbleH - fontSize) * 0.5f - 2.0f,
					bubbleW, fontSize + 4.0f,
					D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
					tipFontName.c_str(), fontSize,
					DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
					DWRITE_TEXT_ALIGNMENT_CENTER);
			}

			tipRenderer->EndFrame();
		}
	});

	window->Show();

	// 启动时立即获取一次天气信息
	g_weatherInfo.Update();

	return window->Run();
}
