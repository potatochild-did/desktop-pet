#include "DesktopPetApp.h"

int main() {
    try {
        DesktopPetApp app(300, 300, "pet.png");
        app.run();
    } catch (const std::exception& e) {
        return -1;
    }
    return 0;
}
