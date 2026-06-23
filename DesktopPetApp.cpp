#include "DesktopPetApp.h"
#include <iostream>

// ================ 构造 ================
DesktopPetApp::DesktopPetApp(int w, int h, const std::string& imagePath)
    : width(w), height(h), isDragging(false)
{
    // 加载贴图
    if (!petTexture.loadFromFile(imagePath)) {
        std::cerr << "❌ 加载 " << imagePath << " 失败！" << std::endl;
        throw std::runtime_error("加载图片失败");
    }
    petSprite.setTexture(petTexture);

    // 缩放以适应指定尺寸（保持比例）
    sf::FloatRect bounds = petSprite.getLocalBounds();
    float scaleX = (float)width  / bounds.width;
    float scaleY = (float)height / bounds.height;
    float scale  = std::min(scaleX, scaleY);
    petSprite.setScale(scale, scale);

    // 居中
    sf::FloatRect newBounds = petSprite.getGlobalBounds();
    petSprite.setPosition(
        (width  - newBounds.width)  / 2.0f,
        (height - newBounds.height) / 2.0f
    );

    // 创建无边框隐藏窗口（仅用于 GL 上下文 + 事件）
    window.create(sf::VideoMode(width, height), "桌宠", sf::Style::None);
    window.setPosition(sf::Vector2i(100, 100));
    hwnd = window.getSystemHandle();

    // Win32 分层窗口（逐像素 alpha 透明）+ 置顶
    SetWindowLong(hwnd, GWL_EXSTYLE,
        GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TOOLWINDOW);
    SetWindowPos(hwnd, HWND_TOPMOST, 100, 100, width, height, SWP_SHOWWINDOW);

    // 离屏渲染纹理
    renderTexture.create(width, height);
}

// ================ 析构 ================
DesktopPetApp::~DesktopPetApp() {
    window.close();
}

// ================ 渲染到离屏纹理 ================
void DesktopPetApp::render() {
    renderTexture.clear(sf::Color::Transparent);
    renderTexture.draw(petSprite);
    renderTexture.display();
}

// ================ Win32 逐像素透明显示 ================
void DesktopPetApp::updateLayeredWindow() {
    sf::Image image = renderTexture.getTexture().copyToImage();

    // 构建 BITMAPINFO（32位 BGRA）
    BITMAPV5HEADER bi = {};
    bi.bV5Size        = sizeof(BITMAPV5HEADER);
    bi.bV5Width       = image.getSize().x;
    bi.bV5Height      = -(int)image.getSize().y;  // 负值 = 自上而下
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_RGB;

    HDC screenDC = GetDC(NULL);
    void* bits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(screenDC,
        (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);

    // 像素 RGBA → BGRA
    const sf::Uint8* src = image.getPixelsPtr();
    sf::Uint8* dst = (sf::Uint8*)bits;
    for (int y = 0; y < (int)height; y++) {
        for (int x = 0; x < (int)width; x++) {
            unsigned int si = (y * width + x) * 4;
            dst[si + 0] = src[si + 2];  // B
            dst[si + 1] = src[si + 1];  // G
            dst[si + 2] = src[si + 0];  // R
            dst[si + 3] = src[si + 3];  // A
        }
    }

    HDC memDC = CreateCompatibleDC(screenDC);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, hBitmap);

    POINT ptPos   = { window.getPosition().x, window.getPosition().y };
    SIZE  sizeWnd = { width, height };
    POINT ptSrc   = { 0, 0 };
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

    ::UpdateLayeredWindow(hwnd, screenDC, &ptPos, &sizeWnd,
        memDC, &ptSrc, 0, &blend, ULW_ALPHA);

    SelectObject(memDC, oldBmp);
    DeleteObject(hBitmap);
    DeleteDC(memDC);
    ReleaseDC(NULL, screenDC);
}

// ================ 事件处理 ================
void DesktopPetApp::handleEvents() {
    sf::Event event;
    while (window.pollEvent(event)) {
        if (event.type == sf::Event::Closed)
            window.close();

        if (event.type == sf::Event::KeyPressed &&
            event.key.code == sf::Keyboard::Escape)
            window.close();

        // 鼠标按下 → 开始拖拽
        if (event.type == sf::Event::MouseButtonPressed &&
            event.mouseButton.button == sf::Mouse::Left) {
            isDragging = true;
            // 记录点击位置与窗口左上角的偏移
            POINT cursorPos;
            GetCursorPos(&cursorPos);
            dragOffset.x = cursorPos.x - window.getPosition().x;
            dragOffset.y = cursorPos.y - window.getPosition().y;
        }

        // 鼠标释放 → 结束拖拽
        if (event.type == sf::Event::MouseButtonReleased &&
            event.mouseButton.button == sf::Mouse::Left) {
            isDragging = false;
        }
    }

    // 拖拽中 → 移动窗口
    if (isDragging) {
        POINT cursorPos;
        GetCursorPos(&cursorPos);
        window.setPosition(sf::Vector2i(
            cursorPos.x - dragOffset.x,
            cursorPos.y - dragOffset.y
        ));
    }
}

// ================ 主循环 ================
void DesktopPetApp::run() {
    while (window.isOpen()) {
        handleEvents();
        render();
        updateLayeredWindow();
    }
}
