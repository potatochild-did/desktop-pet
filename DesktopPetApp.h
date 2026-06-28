#pragma once
#include <SFML/Graphics.hpp>
#include <Windows.h>
#include <string>
#include <vector>
#include <map>

enum class PetState {
    Idle, Walk, Eat, Sleep, Grab, Click
};

struct AnimSet {
    std::vector<sf::Texture> texL, texR;
    std::vector<sf::Sprite>  spL, spR;
};

class DesktopPetApp {
private:
    sf::RenderWindow   window;
    sf::RenderTexture  renderTexture;
    sf::Sprite         petSprite;
    HWND               hwnd;
    int                width, height;

    PetState           currentState, prevState;
    std::map<PetState, std::vector<sf::Texture>> texturesL, texturesR;
    std::map<PetState, std::vector<sf::Sprite>>  sprites, spritesR;
    // 多个点击动画
    std::vector<AnimSet> clickAnims;
    int                  currentClickIdx;
    int                  currentFrame;
    sf::Clock            animClock, stateClock;

    bool   isDragging;
    POINT  dragOffset, mouseDownPos;

    float  idleTimer, walkTimer, walkTargetX;
    int    walkDirection;
    float  petScreenX;
    float  baseScaleX, baseScaleY;
    int    screenW, screenH;
    bool   needsRedraw;

    int  loadFrames(PetState state, const std::string& prefix, const std::string& prefixR);
    void loadClickAnims();
    void pickClickAnim();
    bool clampToScreen();
    std::vector<sf::Sprite>& getSprites();
    void applySprite();
    void setState(PetState newState);
    void updateAnimation();
    void updateBehavior(float dt);
    void render();
    void updateLayeredWindow();
    void handleEvents();

public:
    DesktopPetApp(int w, int h);
    ~DesktopPetApp();
    void run();
};
