#include <SFML/Graphics.hpp>
#include <Windows.h>
#include <iostream>
#include <algorithm>

// 用 render texture 的内容更新分层窗口
void updateWindow(sf::RenderWindow& window, const sf::Image& image) {
    HWND hwnd = window.getSystemHandle();

    // 构建 BITMAPINFO（32位 BGRA，带 alpha）
    BITMAPV5HEADER bi = {};
    bi.bV5Size        = sizeof(BITMAPV5HEADER);
    bi.bV5Width       = image.getSize().x;
    bi.bV5Height      = -(int)image.getSize().y;  // 负值=自上而下
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_RGB;

    HDC screenDC = GetDC(NULL);
    void* bits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(screenDC,
        (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);

    // 复制像素数据（RGBA -> BGRA）
    const sf::Uint8* src = image.getPixelsPtr();
    sf::Uint8* dst = (sf::Uint8*)bits;
    unsigned int w = image.getSize().x;
    unsigned int h = image.getSize().y;
    for (unsigned int y = 0; y < h; y++) {
        for (unsigned int x = 0; x < w; x++) {
            unsigned int si = (y * w + x) * 4;
            dst[si + 0] = src[si + 2];  // B
            dst[si + 1] = src[si + 1];  // G
            dst[si + 2] = src[si + 0];  // R
            dst[si + 3] = src[si + 3];  // A
        }
    }

    HDC memDC = CreateCompatibleDC(screenDC);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, hBitmap);

    POINT ptPos = {window.getPosition().x, window.getPosition().y};
    SIZE sizeWnd = {(int)w, (int)h};
    POINT ptSrc = {0, 0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};

    UpdateLayeredWindow(hwnd, screenDC, &ptPos, &sizeWnd,
        memDC, &ptSrc, 0, &blend, ULW_ALPHA);

    SelectObject(memDC, oldBmp);
    DeleteObject(hBitmap);
    DeleteDC(memDC);
    ReleaseDC(NULL, screenDC);
}

int main() {
    // 加载图片
    sf::Texture texture;
    if (!texture.loadFromFile("pet.png")) {
        std::cerr << "❌ 加载 pet.png 失败！" << std::endl;
        return -1;
    }

    sf::Sprite sprite(texture);

    unsigned int imgW = texture.getSize().x;
    unsigned int imgH = texture.getSize().y;

    // 创建隐藏的 SFML 窗口（仅用于消息循环和获取 HWND）
    sf::RenderWindow window(
        sf::VideoMode(imgW, imgH),
        "我的桌宠",
        sf::Style::None
    );
    window.setPosition(sf::Vector2i(100, 100));

    // 设置为分层窗口（支持逐像素 alpha）
    HWND hwnd = window.getSystemHandle();
    SetWindowLong(hwnd, GWL_EXSTYLE,
        GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TOOLWINDOW);
    SetWindowPos(hwnd, HWND_TOPMOST, 100, 100, imgW, imgH, SWP_SHOWWINDOW);

    // 离屏渲染用 RenderTexture
    sf::RenderTexture renderTex;
    renderTex.create(imgW, imgH);

    // 主循环
    while (window.isOpen()) {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed ||
                (event.type == sf::Event::KeyPressed &&
                 event.key.code == sf::Keyboard::Escape))
                window.close();
        }

        // 渲染到离屏纹理
        renderTex.clear(sf::Color::Transparent);
        renderTex.draw(sprite);
        renderTex.display();

        // 获取渲染结果，更新分层窗口
        sf::Image image = renderTex.getTexture().copyToImage();
        updateWindow(window, image);

        // SFML 窗口本身保持隐藏，只用于消息处理
    }

    return 0;
}
