#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <vector>
#include <complex>
#include <cmath>
#include <mutex>
#include <atomic>
#include <thread>
#include <algorithm>

#pragma comment(lib, "mmdevapi.lib")

// 简单的 FFT 实现
class SimpleFFT {
public:
    using Complex = std::complex<float>;
    using CArray = std::vector<Complex>;
    const float PI = 3.14159265358979323846f;

    void fft(CArray& x) {
        const size_t N = x.size();
        if (N <= 1) return;

        CArray even(N / 2);
        CArray odd(N / 2);
        
        for (size_t i = 0; i < N / 2; ++i) {
            even[i] = x[2 * i];
            odd[i] = x[2 * i + 1];
        }

        fft(even);
        fft(odd);

        for (size_t k = 0; k < N / 2; ++k) {
            Complex t = std::polar(1.0f, -2.0f * PI * k / N) * odd[k];
            x[k] = even[k] + t;
            x[k + N / 2] = even[k] - t;
        }
    }
};

class AudioVisualizer {
private:
    std::atomic<bool> m_running;
    std::thread m_captureThread;
    std::mutex m_dataMutex;
    
    std::vector<float> m_spectrumData; // 归一化后的频谱数据 (0.0 - 1.0)
    const int FFT_SIZE = 512;          // FFT 大小
    SimpleFFT fftSolver;

public:
    AudioVisualizer() : m_running(false) {
        m_spectrumData.resize(FFT_SIZE / 2, 0.0f);
    }

    ~AudioVisualizer() {
        Stop();
    }

    void Start() {
        if (m_running) return;
        m_running = true;
        m_captureThread = std::thread(&AudioVisualizer::CaptureLoop, this);
    }

    void Stop() {
        m_running = false;
        if (m_captureThread.joinable()) {
            m_captureThread.join();
        }
    }

    // 获取频谱数据（线程安全）
    std::vector<float> GetSpectrum() {
        std::lock_guard<std::mutex> lock(m_dataMutex);
        return m_spectrumData;
    }

private:
    void CaptureLoop() {
        CoInitialize(NULL);

        IMMDeviceEnumerator* pEnumerator = nullptr;
        IMMDevice* pDevice = nullptr;
        IAudioClient* pAudioClient = nullptr;
        IAudioCaptureClient* pCaptureClient = nullptr;
        WAVEFORMATEX* pwfx = nullptr;

        HRESULT hr;

        // 1. 获取设备枚举器
        hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, 
            __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
        
        // 2. 获取默认渲染设备
        if (SUCCEEDED(hr)) {
            hr = pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);
        }

        // 3. 激活音频客户端
        if (SUCCEEDED(hr)) {
            hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&pAudioClient);
        }

        // 4. 获取混合格式
        if (SUCCEEDED(hr)) {
            hr = pAudioClient->GetMixFormat(&pwfx);
        }

        // 5. 初始化 Loopback
        if (SUCCEEDED(hr)) {
            // 请求 100ms 缓冲区
            hr = pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 
                AUDCLNT_STREAMFLAGS_LOOPBACK, 
                1000000, 0, pwfx, NULL);
        }

        // 6. 获取捕获服务
        if (SUCCEEDED(hr)) {
            hr = pAudioClient->GetService(__uuidof(IAudioCaptureClient), (void**)&pCaptureClient);
        }

        // 7. 开始捕获
        if (SUCCEEDED(hr)) {
            hr = pAudioClient->Start();
        }

        if (FAILED(hr)) {
            // 初始化失败，清理并退出
            if (pwfx) CoTaskMemFree(pwfx);
            if (pCaptureClient) pCaptureClient->Release();
            if (pAudioClient) pAudioClient->Release();
            if (pDevice) pDevice->Release();
            if (pEnumerator) pEnumerator->Release();
            CoUninitialize();
            m_running = false;
            return;
        }

        UINT32 packetLength = 0;
        std::vector<float> audioBuffer; // 用于累积足够的样本进行 FFT
        std::vector<SimpleFFT::Complex> fftBuffer(FFT_SIZE);

        while (m_running) {
            // 简单的休眠以等待数据
            std::this_thread::sleep_for(std::chrono::milliseconds(10));

            hr = pCaptureClient->GetNextPacketSize(&packetLength);
            if (FAILED(hr)) break;

            while (packetLength != 0) {
                BYTE* pData;
                UINT32 numFramesAvailable;
                DWORD flags;

                hr = pCaptureClient->GetBuffer(&pData, &numFramesAvailable, &flags, NULL, NULL);
                if (FAILED(hr)) break;

                if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                    // 静音，填充 0
                    for(UINT32 i=0; i<numFramesAvailable; ++i) audioBuffer.push_back(0.0f);
                } else {
                    // 处理数据
                    // 假设是 float 格式 (WAVE_FORMAT_IEEE_FLOAT)
                    // 如果 pwfx->wFormatTag 是 WAVE_FORMAT_EXTENSIBLE，需要检查 SubFormat
                    bool isFloat = (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) ||
                                   (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && 
                                    reinterpret_cast<WAVEFORMATEXTENSIBLE*>(pwfx)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);

                    if (isFloat && pwfx->wBitsPerSample == 32) {
                        float* pFloatData = (float*)pData;
                        int channels = pwfx->nChannels;

                        for (UINT32 i = 0; i < numFramesAvailable; ++i) {
                            float sample = 0.0f;
                            for (int c = 0; c < channels; ++c) {
                                sample += pFloatData[i * channels + c];
                            }
                            sample /= channels; // 简单的下混
                            audioBuffer.push_back(sample);
                        }
                    } else {
                        // 不支持的格式，填充 0
                         for(UINT32 i=0; i<numFramesAvailable; ++i) audioBuffer.push_back(0.0f);
                    }
                }

                pCaptureClient->ReleaseBuffer(numFramesAvailable);
                hr = pCaptureClient->GetNextPacketSize(&packetLength);
            }

            // 如果累积了足够的数据，进行 FFT
            while (audioBuffer.size() >= FFT_SIZE) {
                // 复制数据到 FFT 缓冲区
                for (int i = 0; i < FFT_SIZE; ++i) {
                    // 加汉宁窗
                    float window = 0.5f * (1.0f - std::cos(2.0f * 3.14159265f * i / (FFT_SIZE - 1)));
                    fftBuffer[i] = SimpleFFT::Complex(audioBuffer[i] * window, 0.0f);
                }

                // 执行 FFT
                fftSolver.fft(fftBuffer);

                // 计算幅值并更新
                std::vector<float> newSpectrum(FFT_SIZE / 2);
                for (int i = 0; i < FFT_SIZE / 2; ++i) {
                    float magnitude = std::abs(fftBuffer[i]);
                    // 对数缩放：log(1 + mag)
                    newSpectrum[i] = std::log10(1.0f + magnitude * 10.0f) * 0.5f; 
                    // 简单的增益调整
                }

                // 移除已处理的数据 (这里做一个简单的 overlap，步进一半)
                // 为了简单，直接移除 FFT_SIZE (无重叠) 或移除一半
                if (audioBuffer.size() >= FFT_SIZE) {
                    audioBuffer.erase(audioBuffer.begin(), audioBuffer.begin() + FFT_SIZE / 2);
                }

                // 更新共享数据 (带平滑)
                {
                    std::lock_guard<std::mutex> lock(m_dataMutex);
                    if (m_spectrumData.size() != newSpectrum.size()) {
                        m_spectrumData = newSpectrum;
                    } else {
                        // 指数平滑
                        for (size_t i = 0; i < newSpectrum.size(); ++i) {
                            m_spectrumData[i] = m_spectrumData[i] * 0.3f + newSpectrum[i] * 0.7f;
                        }
                    }
                }
            }
        }

        // 清理
        if (pAudioClient) pAudioClient->Stop();
        if (pwfx) CoTaskMemFree(pwfx);
        if (pCaptureClient) pCaptureClient->Release();
        if (pAudioClient) pAudioClient->Release();
        if (pDevice) pDevice->Release();
        if (pEnumerator) pEnumerator->Release();
        CoUninitialize();
    }
};
