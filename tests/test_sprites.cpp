// Regole di scelta di fotogramma e direzione (cSprite); con i dati estratti controlla anche tutti i file degli sprite.
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cSprite.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("riga %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    CHECK(SpriteDirection(0.0f, 8) == 0);
    CHECK(SpriteDirection(3.1415927f, 8) == 4);
    CHECK(SpriteDirection(-1.5707964f, 4) == 3);
    CHECK(SpriteDirection(1.5707964f, 2) == 1);
    CHECK(SpriteDirection(2.0f, 1) == 0);

    cSpriteAnimation animation;
    animation.directions = 1;
    animation.width = animation.height = 48;
    animation.space_x = animation.space_y = 49;
    animation.origin_x = 24;
    animation.origin_y = 35;
    animation.frames = {{0, 100, 0, 0, 1.0f}, {1, 100, 0, -2, 0.9f}};
    CHECK(SpriteFrameAt(animation, 0) == 0);
    CHECK(SpriteFrameAt(animation, 100) == 0);  // estremo compreso
    CHECK(SpriteFrameAt(animation, 101) == 1);
    CHECK(SpriteFrameAt(animation, 200) == 0);  // si ricomincia
    const SpriteQuad quad = SpriteQuadAt(animation, 0.0f, 150);
    CHECK(quad.source_x == 0 && quad.source_y == 49);
    CHECK(quad.width == 44 && quad.height == 44);  // 48 - int(4,8)
    CHECK(quad.off_x == -22 && quad.off_y == -35);  // -24 + 2 e -2 - 35 + 2

    cSpriteData data;
    animation.type = SpriteAnimationType::Stand;
    data.animations.push_back(animation);
    cSprite sprite(&data);
    sprite.Restart(1000);
    CHECK(!sprite.Draw(1000, 0.0f));
    sprite.SetAnimation(SpriteAnimationType::Stand);
    CHECK(sprite.Draw(1150, 0.0f)->source_y == 49);  // il tempo corre anche prima di avere l'animazione

    const std::filesystem::path folder = "analysis/pak/Assets/Sprites";
    if (!std::filesystem::exists(folder)) {
        std::printf("dati non estratti: controllo dei file saltato\n");
        return 0;
    }
    int files = 0, animations = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(entry.path().string());
        CHECK(document);
        const auto sprite_data = LoadSprite(*document);
        CHECK(sprite_data && !sprite_data->file.empty() && !sprite_data->animations.empty());
        for (const cSpriteAnimation& item : sprite_data->animations) {
            CHECK(item.width > 0 && !item.frames.empty());
            ++animations;
        }
        ++files;
    }
    std::printf("sprite %d, animazioni %d\n", files, animations);
    CHECK(files == 57);
    return 0;
}
