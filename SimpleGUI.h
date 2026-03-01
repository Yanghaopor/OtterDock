#pragma once
#include "OtterCreatAlpha3.5/Otter2D.h"
#include <string>
#include <functional>
#include <cmath>
#include <cstdio>

class SimpleGUI {
public:
    Otter::Graphics2D::Renderer* renderer;
    float mouseX = 0, mouseY = 0;
    bool mouseDown = false;
    bool mouseClicked = false; // Set to true for one frame on release
    
    // Layout
    float cursorX = 20, cursorY = 20;
    float lineHeight = 40;
    
    void Begin(Otter::Graphics2D::Renderer* r, float mx, float my, bool down, bool clicked) {
        renderer = r;
        mouseX = mx;
        mouseY = my;
        mouseDown = down;
        mouseClicked = clicked;
        cursorX = 20;
        cursorY = 20;
    }
    
    void Label(const std::wstring& text, float fontSize = 16.0f) {
        renderer->DrawText(text, cursorX, cursorY, 400, lineHeight, 
            D2D1::ColorF(0,0,0), L"Segoe UI", fontSize);
        cursorY += lineHeight;
    }
    
    bool Button(const std::wstring& label) {
        float w = 200;
        float h = 30;
        bool hovered = (mouseX >= cursorX && mouseX <= cursorX + w && mouseY >= cursorY && mouseY <= cursorY + h);
        
        D2D1_COLOR_F color = hovered ? D2D1::ColorF(0.9f, 0.9f, 0.9f) : D2D1::ColorF(0.8f, 0.8f, 0.8f);
        if (hovered && mouseDown) color = D2D1::ColorF(0.7f, 0.7f, 0.7f);
        
        renderer->FillRoundedRect(cursorX, cursorY, w, h, 4.0f, color);
        renderer->DrawRoundedRect(cursorX, cursorY, w, h, 4.0f, D2D1::ColorF(0.6f, 0.6f, 0.6f), 1.0f);
        
        renderer->DrawText(label, cursorX, cursorY + 5, w, h, 
            D2D1::ColorF(0,0,0), L"Segoe UI", 14.0f, 
            DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
            
        cursorY += lineHeight;
        return hovered && mouseClicked;
    }
    
    void Checkbox(const std::wstring& label, bool* value) {
        float size = 20;
        bool hovered = (mouseX >= cursorX && mouseX <= cursorX + 300 && mouseY >= cursorY && mouseY <= cursorY + size);
        
        if (hovered && mouseClicked) *value = !*value;
        
        // Draw box
        renderer->DrawRect(cursorX, cursorY, size, size, D2D1::ColorF(0,0,0), 1.0f);
        if (*value) {
            renderer->FillRect(cursorX + 4, cursorY + 4, size - 8, size - 8, D2D1::ColorF(0, 0.5f, 1.0f));
        }
        
        // Draw label
        renderer->DrawText(label, cursorX + 30, cursorY, 300, size + 5, 
            D2D1::ColorF(0,0,0), L"Segoe UI", 16.0f);
            
        cursorY += lineHeight;
    }
    
    void Slider(const std::wstring& label, float* value, float min, float max) {
        float w = 200;
        float h = 4;
        float y = cursorY + 25; // More space for label
        
        renderer->DrawText(label, cursorX, cursorY, 300, 20, D2D1::ColorF(0,0,0), L"Segoe UI", 12.0f);
        wchar_t valueText[64];
        swprintf_s(valueText, L"%.2f", *value);
        renderer->DrawText(valueText, cursorX + 220, cursorY, 120, 20, D2D1::ColorF(0,0,0), L"Segoe UI", 12.0f);
        
        // Track
        renderer->FillRect(cursorX, y, w, h, D2D1::ColorF(0.8f, 0.8f, 0.8f));
        
        // Knob
        float t = (*value - min) / (max - min);
        t = std::fmax(0.0f, std::fmin(1.0f, t));
        float kx = cursorX + t * w;
        
        renderer->FillEllipse(kx, y + h/2, 8, 8, D2D1::ColorF(0, 0.5f, 1.0f));
        
        // Interaction
        if (mouseDown && mouseX >= cursorX && mouseX <= cursorX + w && mouseY >= cursorY && mouseY <= cursorY + 40) {
            float nt = (mouseX - cursorX) / w;
            *value = min + nt * (max - min);
            *value = std::fmax(min, std::fmin(max, *value));
        }
        
        cursorY += lineHeight;
    }

    void RGBColorPicker(const std::wstring& label, float* r, float* g, float* b) {
        Label(label);
        float oldY = cursorY;
        
        // Preview
        renderer->FillRect(cursorX + 220, cursorY - lineHeight, 40, 40, D2D1::ColorF(*r, *g, *b));
        renderer->DrawRect(cursorX + 220, cursorY - lineHeight, 40, 40, D2D1::ColorF(0,0,0), 1.0f);

        Slider(L"红", r, 0.0f, 1.0f);
        Slider(L"绿", g, 0.0f, 1.0f);
        Slider(L"蓝", b, 0.0f, 1.0f);
    }
};
