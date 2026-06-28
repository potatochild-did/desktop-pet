#include "DesktopPetApp.h"
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <cmath>

// ================ 构造 ================
DesktopPetApp::DesktopPetApp(int w, int h)
    : width(w), height(h),
      currentState(PetState::Idle), prevState(PetState::Idle),
      currentClickIdx(0), currentFrame(0),
      isDragging(false),
      baseScaleX(1), baseScaleY(1),
      idleTimer(0), walkTimer(0), walkTargetX(0), walkDirection(-1),
      petScreenX(100)
{
    srand((unsigned)time(nullptr));

    screenW = GetSystemMetrics(SM_CXSCREEN);
    screenH = GetSystemMetrics(SM_CYSCREEN);

    // 加载帧（自动识别）
    int nIdle  = loadFrames(PetState::Idle,  "idle",  "idle_r");
    int nWalk  = loadFrames(PetState::Walk,  "walk",  "walk_r");
    int nEat   = loadFrames(PetState::Eat,   "eat",   "eat_r");
    int nSleep = loadFrames(PetState::Sleep, "sleep", "sleep_r");
    int nGrab  = loadFrames(PetState::Grab,  "grab",  "grab_r");
    loadClickAnims();

    std::cout << "帧: idle=" << nIdle << " walk=" << nWalk
              << " eat=" << nEat << " sleep=" << nSleep
              << " grab=" << nGrab << " clickAnims=" << clickAnims.size() << std::endl;

    // 取存在的初始精灵
    PetState order[] = {PetState::Idle, PetState::Walk, PetState::Click, PetState::Eat, PetState::Sleep, PetState::Grab};
    for (auto s : order) {
        if (!sprites[s].empty()) {
            petSprite = sprites[s][0];
            currentState = s;
            break;
        }
    }

    window.create(sf::VideoMode(width, height), "桌宠", sf::Style::None);
    window.setPosition(sf::Vector2i(100, 100));
    hwnd = window.getSystemHandle();

    SetWindowLong(hwnd, GWL_EXSTYLE,
        GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TOOLWINDOW);
    SetWindowPos(hwnd, HWND_TOPMOST, 100, 100, width, height, SWP_SHOWWINDOW);

    renderTexture.create(width, height);
    clampToScreen();
    needsRedraw = true;

    std::cout << "宠物就绪 W=走 E=吃 S=睡 I=待机" << std::endl;
}

DesktopPetApp::~DesktopPetApp() { window.close(); }

// ================ 帧加载 ================
int DesktopPetApp::loadFrames(PetState state, const std::string& prefix, const std::string& prefixR) {

    auto loadOneSet = [&](const std::string& pfx, std::vector<sf::Sprite>& target,
                           std::vector<sf::Texture>& texStore) {
        // 第一遍：加载纹理，记录最大尺寸
        struct Raw { sf::Texture tex; float ow, oh; };
        std::vector<Raw> raws;
        float maxW = 0, maxH = 0;

        for (int i = 0; ; i++) {
            std::string path = "frames/" + pfx + "_" + std::to_string(i) + ".png";
            sf::Texture tex;
            if (!tex.loadFromFile(path)) break;
            tex.setSmooth(true);
            sf::FloatRect b = sf::Sprite(tex).getLocalBounds();
            if (b.width > maxW) maxW = b.width;
            if (b.height > maxH) maxH = b.height;
            raws.push_back({std::move(tex), b.width, b.height});
        }

        if (raws.empty()) return;

        // 统一缩放：用最大尺寸保证所有帧都在窗口内
        float sc = std::min((float)width / maxW, (float)height / maxH);
        baseScaleX = sc;
        baseScaleY = sc;

        texStore.reserve(raws.size());  // 防止 push_back 重分配导致精灵纹理引用失效
        for (auto& r : raws) {
            texStore.push_back(std::move(r.tex));
            sf::Sprite spr(texStore.back());
            spr.setOrigin(r.ow / 2.0f, r.oh / 2.0f);
            spr.setPosition(width / 2.0f, height / 2.0f);
            spr.setScale(sc, sc);
            target.push_back(spr);
        }
    };

    loadOneSet(prefix, sprites[state], texturesL[state]);
    if (!prefixR.empty())
        loadOneSet(prefixR, spritesR[state], texturesR[state]);

    return (int)sprites[state].size();
}

// ================ 扫描并加载所有点击动画 ================
void DesktopPetApp::loadClickAnims() {
    // 扫描 click, click2, click3... 前缀
    std::vector<std::string> prefixes;
    if (std::ifstream("frames/click_0.png").good()) prefixes.push_back("click");
    for (int i = 2; ; i++) {
        std::string p = "click" + std::to_string(i);
        if (std::ifstream("frames/" + p + "_0.png").good())
            prefixes.push_back(p);
        else break;
    }

    for (auto& pfx : prefixes) {
        AnimSet as;
        float refSc = -1;
        auto load = [&](const std::string& p, std::vector<sf::Sprite>& target,
                         std::vector<sf::Texture>& texStore) {
            struct Raw { sf::Texture tex; float ow, oh; };
            std::vector<Raw> raws;
            float maxW = 0, maxH = 0;
            for (int i = 0; ; i++) {
                std::string path = "frames/" + p + "_" + std::to_string(i) + ".png";
                sf::Texture tex;
                if (!tex.loadFromFile(path)) break;
                tex.setSmooth(true);
                sf::FloatRect b = sf::Sprite(tex).getLocalBounds();
                maxW = std::max(maxW, b.width);
                maxH = std::max(maxH, b.height);
                raws.push_back({std::move(tex), b.width, b.height});
            }
            if (raws.empty()) return;
            if (refSc < 0) {
                refSc = std::min((float)width / maxW, (float)height / maxH);
                baseScaleX = refSc;
                baseScaleY = refSc;
            }
            texStore.reserve(raws.size());
            for (auto& r : raws) {
                texStore.push_back(std::move(r.tex));
                sf::Sprite spr(texStore.back());
                spr.setOrigin(r.ow/2, r.oh/2);
                spr.setPosition(width/2, height/2);
                spr.setScale(refSc, refSc);
                target.push_back(spr);
            }
        };
        load(pfx, as.spL, as.texL);
        // 点击动画不分左右，不加载 _r 帧
        if (!as.spL.empty()) {
            clickAnims.push_back(std::move(as));
            std::cout << "  点击动画 '" << pfx << "': " << as.spL.size() << "帧" << std::endl;
        }
    }
}

void DesktopPetApp::pickClickAnim() {
    if (clickAnims.empty()) return;
    currentClickIdx = rand() % clickAnims.size();
}

// ================ 获取当前方向对应的帧集 ================
std::vector<sf::Sprite>& DesktopPetApp::getSprites() {
    // 点击动画不分左右
    if (currentState == PetState::Click && currentClickIdx < (int)clickAnims.size()) {
        return clickAnims[currentClickIdx].spL;
    }
    if (walkDirection > 0 && !spritesR[currentState].empty())
        return spritesR[currentState];
    return sprites[currentState];
}

void DesktopPetApp::applySprite() {
    auto& sp = getSprites();
    if (!sp.empty())
        petSprite = sp[currentFrame % sp.size()];
}

// ================ 屏幕约束 ================
bool DesktopPetApp::clampToScreen() {
    sf::Vector2i pos = window.getPosition();
    int marginX = width / 2;
    int marginY = height / 4;
    int oldX = pos.x;

    if (pos.x < -marginX)          pos.x = -marginX;
    if (pos.x > screenW - width + marginX) pos.x = screenW - width + marginX;
    if (pos.y < -marginY)          pos.y = -marginY;
    if (pos.y > screenH - height + marginY) pos.y = screenH - height + marginY;

    window.setPosition(pos);
    petScreenX = (float)pos.x;
    return (pos.x != oldX);
}

// ================ 状态切换 ================
void DesktopPetApp::setState(PetState newState) {
    if (currentState == newState) return;

    // 点击动画用 clickAnims
    if (newState == PetState::Click) {
        if (clickAnims.empty() || currentClickIdx >= (int)clickAnims.size()) return;
        auto& sp = clickAnims[currentClickIdx].spL;  // 不分左右
        if (sp.empty()) return;
        currentState = newState;
        currentFrame = 0;
        petSprite = sp[0];
        animClock.restart();
        stateClock.restart();
        needsRedraw = true;
        return;
    }

    auto& sp = (newState == PetState::Walk && walkDirection > 0 && !spritesR[newState].empty())
               ? spritesR[newState] : sprites[newState];
    if (sp.empty()) return;

    currentState = newState;
    currentFrame = 0;
    petSprite = sp[0];
    animClock.restart();
    stateClock.restart();

    if (newState == PetState::Walk) {
        walkTimer = 0;
    }
    needsRedraw = true;
}

// ================ 动画更新 ================
void DesktopPetApp::updateAnimation() {
    auto& sp = getSprites();
    if (sp.empty()) return;

    float interval = 0.5f;
    switch (currentState) {
        case PetState::Idle:  interval = 0.8f; break;
        case PetState::Walk:  interval = 0.1f; break;  // 24帧密集
        case PetState::Click: interval = 0.033f; break; // 30fps 匹配原视频
        case PetState::Eat:   interval = 0.2f; break;
        case PetState::Sleep: interval = 1.0f; break;
        case PetState::Grab:  interval = 0.5f; break;
    }

    if (animClock.getElapsedTime().asSeconds() >= interval) {
        // 点击动画播完回到原状态
        if (currentState == PetState::Click && currentFrame + 1 >= (int)sp.size()) {
            setState(prevState);
        } else {
            currentFrame = (currentFrame + 1) % sp.size();
            petSprite = sp[currentFrame];
        }
        animClock.restart();
        needsRedraw = true;
    }
}

// ================ 行为更新 ================
void DesktopPetApp::updateBehavior(float dt) {
    // 点击动画播放中不处理自动行为
    if (currentState == PetState::Click) return;
    idleTimer += dt;

    // 待机 → 走路
    if (currentState == PetState::Idle) {
        if (!sprites[PetState::Walk].empty()) {
            if (idleTimer > 5.0f + (rand() % 100) / 20.0f) {
                int distLeft  = (int)petScreenX;
                int distRight = screenW - (int)petScreenX;
                walkDirection = (distLeft > distRight) ? -1 : 1;
                setState(PetState::Walk);
                walkTargetX = petScreenX + walkDirection * (80 + rand() % 120);
                if (walkTargetX < width/2) walkTargetX = (float)(width/2);
                if (walkTargetX > screenW - width/2) walkTargetX = (float)(screenW - width/2);
                idleTimer = 0;
            }
        }
        if (!sprites[PetState::Eat].empty() && idleTimer > 15.0f && (rand() % 100) < 2) {
            setState(PetState::Eat);
            idleTimer = 0;
        }
    }

    // 走路
    if (currentState == PetState::Walk) {
        walkTimer += dt;

        // 提前检测碰墙掉头
        int mx = width / 2;
        if ((petScreenX <= mx && walkDirection < 0) ||
            (petScreenX >= screenW - mx && walkDirection > 0)) {
            walkDirection = -walkDirection;
            walkTargetX = petScreenX + walkDirection * (80 + rand() % 120);
            applySprite();
            needsRedraw = true;
        }

        float step = 50.0f * dt;
        petScreenX += step * (float)walkDirection;
        window.setPosition(sf::Vector2i((int)std::round(petScreenX), window.getPosition().y));
        clampToScreen();
        needsRedraw = true;

        bool reached = (walkDirection > 0 && petScreenX >= walkTargetX) ||
                       (walkDirection < 0 && petScreenX <= walkTargetX);
        if (reached || walkTimer > 4.0f) {
            if (!sprites[PetState::Idle].empty())
                setState(PetState::Idle);
            idleTimer = 0;
        }
    }

    // 吃饭
    if (currentState == PetState::Eat) {
        if (stateClock.getElapsedTime().asSeconds() > 3.0f) {
            if (!sprites[PetState::Idle].empty())
                setState(PetState::Idle);
            idleTimer = 0;
        }
    }

    // 自动睡觉
    if (currentState == PetState::Idle && idleTimer > 30.0f &&
        !sprites[PetState::Sleep].empty()) {
        setState(PetState::Sleep);
    }
}

// ================ 渲染 ================
void DesktopPetApp::render() {
    renderTexture.clear(sf::Color::Transparent);
    renderTexture.draw(petSprite);
    renderTexture.display();
}

// ================ Win32 逐像素透明显示 ================
void DesktopPetApp::updateLayeredWindow() {
    sf::Image image = renderTexture.getTexture().copyToImage();

    BITMAPV5HEADER bi = {};
    bi.bV5Size        = sizeof(BITMAPV5HEADER);
    bi.bV5Width       = image.getSize().x;
    bi.bV5Height      = -(int)image.getSize().y;
    bi.bV5Planes      = 1;
    bi.bV5BitCount    = 32;
    bi.bV5Compression = BI_RGB;

    HDC screenDC = GetDC(NULL);
    void* bits = nullptr;
    HBITMAP hBitmap = CreateDIBSection(screenDC,
        (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, NULL, 0);

    const sf::Uint8* src = image.getPixelsPtr();
    sf::Uint8* dst = (sf::Uint8*)bits;
    for (int y = 0; y < (int)height; y++) {
        for (int x = 0; x < (int)width; x++) {
            unsigned int si = (y * width + x) * 4;
            dst[si + 0] = src[si + 2];
            dst[si + 1] = src[si + 1];
            dst[si + 2] = src[si + 0];
            dst[si + 3] = src[si + 3];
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
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape)
            window.close();

        if (event.type == sf::Event::KeyPressed) {
            switch (event.key.code) {
                case sf::Keyboard::W:
                    walkDirection = ((int)petScreenX > screenW/2) ? -1 : 1;
                    setState(PetState::Walk);
                    walkTargetX = petScreenX + walkDirection * 200;
                    break;
                case sf::Keyboard::E: setState(PetState::Eat);  break;
                case sf::Keyboard::S: setState(PetState::Sleep); break;
                case sf::Keyboard::I: setState(PetState::Idle); break;
                case sf::Keyboard::Left:
                    if (currentState == PetState::Walk) {
                        walkDirection = -1; applySprite(); needsRedraw = true;
                    }
                    break;
                case sf::Keyboard::Right:
                    if (currentState == PetState::Walk) {
                        walkDirection = 1;  applySprite(); needsRedraw = true;
                    }
                    break;
                default: break;
            }
        }

        if (event.type == sf::Event::MouseButtonPressed &&
            event.mouseButton.button == sf::Mouse::Left) {
            isDragging = true;
            GetCursorPos(&mouseDownPos);
            dragOffset.x = mouseDownPos.x - window.getPosition().x;
            dragOffset.y = mouseDownPos.y - window.getPosition().y;
        }

        if (event.type == sf::Event::MouseButtonReleased &&
            event.mouseButton.button == sf::Mouse::Left) {
            isDragging = false;
            // 移动 < 5px 算点击，触发随机点击动画
            POINT cp; GetCursorPos(&cp);
            int dx = cp.x - mouseDownPos.x;
            int dy = cp.y - mouseDownPos.y;
            if (dx*dx + dy*dy < 25 && !clickAnims.empty()
                && currentState != PetState::Click) {
                prevState = currentState;
                pickClickAnim();
                setState(PetState::Click);
            } else {
                if (!sprites[PetState::Idle].empty())
                    setState(PetState::Idle);
            }
            petScreenX = (float)window.getPosition().x;
            idleTimer = 0;
        }
    }

    if (isDragging && currentState != PetState::Click) {
        POINT cp; GetCursorPos(&cp);
        sf::Vector2i np(cp.x - dragOffset.x, cp.y - dragOffset.y);
        window.setPosition(np);
        petScreenX = (float)np.x;
        clampToScreen();
        needsRedraw = true;
    }
}

// ================ 主循环 ================
void DesktopPetApp::run() {
    sf::Clock deltaClock;
    while (window.isOpen()) {
        float dt = deltaClock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        handleEvents();
        updateAnimation();
        if (!isDragging) updateBehavior(dt);

        // 每帧都渲染，避免脏标记漏设导致空白
        render();
        updateLayeredWindow();

        sf::sleep(sf::milliseconds(16));  // ~60fps
    }
}
