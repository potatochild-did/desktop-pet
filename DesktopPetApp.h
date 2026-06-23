#pragma once
#include <SFML/Graphics.hpp>
#include <Windows.h>
#include <string>

class DesktopPetApp {
private:
    sf::RenderWindow   window;         // 隐藏窗口，提供 GL 上下文 + 事件
    sf::RenderTexture  renderTexture;  // 离屏渲染目标
    sf::Texture        petTexture;     // 宠物贴图
    sf::Sprite         petSprite;      // 宠物精灵
    HWND               hwnd;           // Win32 窗口句柄
    int                width, height;  // 窗口/图片尺寸
    bool               isDragging;     // 是否正在拖拽
    POINT              dragOffset;     // 拖拽偏移

    void render();                    // 渲染到离屏纹理
    void updateLayeredWindow();       // Win32 逐像素透明显示
    void handleEvents();              // 处理事件（拖拽、关闭等）

public:
    DesktopPetApp(int w, int h, const std::string& imagePath);
    ~DesktopPetApp();
    void run();  // 唯一外部接口
};
