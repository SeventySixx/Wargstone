#include "MapView.hpp"

#include "Pointer.hpp"

#include "WideLayout.hpp"

#include <algorithm>
#include <cmath>

#include "BinaryXml.hpp"
#include "QuestWorld.hpp"

namespace wargstone::port {

namespace {

const char* const kSites = "Assets/Graphics/Sites.png";
// [Read] 0x00134050 and 0x00133550: the cursor stays at these margins from the screen, the map at these limits.
constexpr float kLeft = 60, kRight = 964, kTop = 50, kBottom = 708;
constexpr float kCameraMinX = 103, kCameraMaxX = 1022, kCameraMinY = -116, kCameraMaxY = 1278;
constexpr float kUnit = 50;    // points per second per unit of push (six for the d-pad)
constexpr float kSnap = 600;   // 12 points per frame
constexpr float kEdgeSpeed = 500;  // port: points per second with the pointer at an edge
constexpr float kBig = 1e6f;   // the map particles are in map points: no floor

std::string Slashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

std::optional<XmlElement> Read(const std::filesystem::path& file) { return LoadBinaryXml(file.string()); }

const XmlElement* Root(const std::optional<XmlElement>& document) {
    return document && !document->children.empty() ? &document->children.front() : nullptr;
}

std::vector<std::filesystem::path> Files(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        if (entry.path().extension() == ".xml") files.push_back(entry.path());
    }
    return files;
}

std::string Code(const std::uint8_t* bytes) { return std::string(bytes, bytes + 4); }

}  // namespace

MapView::MapView(const std::filesystem::path& data)
    : assets_(data / "pak/Assets"),
      particles_([this](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random_); },
                 kBig) {
    particles_.LoadDirectory((assets_ / "Particles").string());
    for (const auto& file : Files(assets_ / "Sprites")) {
        const auto document = Read(file);
        if (!document) continue;
        if (auto sprite = LoadSprite(*document)) sprites_.emplace(sprite->id, *sprite);
    }
    for (const auto& file : Files(assets_ / "Cities")) {
        const auto document = Read(file);
        const XmlElement* root = Root(document);
        if (!root) continue;
        if (root->name == "City") {
            const XmlElement* graphics = root->Child("Graphics");
            city_types_[root->Attribute("id")] = graphics ? std::atoi(graphics->Attribute("type").c_str()) : 0;
            if (graphics) pictures_[root->Attribute("id")] = std::atoi(graphics->Attribute("icon").c_str());
        } else if (root->name == "Waypoints") {
            for (const XmlElement& point : root->children) {
                waypoint_types_[point.Attribute("id")] = std::atoi(point.Attribute("type").c_str());
                pictures_[point.Attribute("id")] = std::atoi(point.Attribute("icon").c_str());
            }
        }
    }
    for (const auto& file : Files(assets_ / "Ruins")) {
        const auto document = Read(file);
        const XmlElement* root = Root(document);
        if (!root) continue;
        const XmlElement* graphics = root->Child("Graphics");
        // [Read] 0x001db378: the drawing on the map is chosen by the `type` of `Data`; `icon` is the little figure of
        // the sheet.
        const XmlElement* data = root->Child("Data");
        ruin_icons_[root->Attribute("id")] = data ? std::atoi(data->Attribute("type").c_str()) : 0;
        pictures_[root->Attribute("id")] = graphics ? std::atoi(graphics->Attribute("icon").c_str()) : 0;
    }
    for (const auto& file : Files(assets_ / "Professions")) {
        const auto document = Read(file);
        const XmlElement* root = Root(document);
        const XmlElement* portraits = root ? root->Child("Portraits") : nullptr;
        if (!portraits) continue;
        for (const XmlElement& portrait : portraits->children) {
            hero_sprites_[root->Attribute("id")].push_back(portrait.Attribute("sprite"));
        }
    }
    for (const auto& file : Files(assets_ / "Encounters")) {
        const auto document = Read(file);
        const XmlElement* root = Root(document);
        if (!root) continue;
        const XmlElement* sprite = root->Child("Sprite");
        const XmlElement* road = root->Child("Location");
        if (!sprite || !road) continue;
        encounter_sprites_[root->Attribute("id")] = sprite->Attribute("id");
        encounter_roads_[root->Attribute("id")] = {road->Attribute("start"), road->Attribute("end")};
    }
}

std::string MapView::MonsterSprite(const std::string& monster) {
    const auto [found, added] = monster_sprites_.try_emplace(monster);
    if (added) {
        const auto document = Read(assets_ / "Monsters" / (monster + ".xml"));
        const XmlElement* root = Root(document);
        if (const XmlElement* sprite = root ? root->Child("Sprite") : nullptr) found->second = sprite->Attribute("id");
    }
    return found->second;
}

void MapView::Open(const WorldMap& map, const std::string& place) {
    const auto found = map.places.find(place);
    if (found == map.places.end()) return;
    cursor_x_ = static_cast<float>(found->second.x);
    cursor_y_ = static_cast<float>(found->second.y);
    // [Verified in game] 0x00133630: camera at (512, 325) from the place. The map (`icon_map`) is drawn 117 points
    // lower, inside a menu shifted by -102: on screen the place falls at (410, 442).
    camera_x_ = cursor_x_ - 410 - extra_ / 2;
    camera_y_ = cursor_y_ - (extra_ > 0 ? 384 : 442);  // in 16:9 the top bar is missing
    ClampCamera();
}

void MapView::SetWide(bool wide) {
    const float extra = wide ? wide::kShift : 0;
    if (extra == extra_) return;
    camera_x_ -= (extra - extra_) / 2;
    extra_ = extra;
    ClampCamera();
}

bool MapView::Under(const SDL_FRect& area) const {
    constexpr float kHalf = 32;  // half a little figure
    for (const auto& [x, y] : {std::pair{cursor_x_, cursor_y_}, std::pair{hero_x_, hero_y_}}) {
        const SDL_FPoint at = Screen(x, y);
        if (at.x > area.x - kHalf && at.x < area.x + area.w + kHalf && at.y > area.y - kHalf &&
            at.y < area.y + area.h + kHalf) {
            return true;
        }
    }
    return false;
}

void MapView::ClampCamera() {
    camera_x_ = std::clamp(camera_x_, kCameraMinX, kCameraMaxX - extra_);
    camera_y_ = std::clamp(camera_y_, extra_ > 0 ? 0.0f : kCameraMinY, kCameraMaxY);  // without the bar the top is visible too
}

void MapView::Follow(float x, float y) {
    camera_x_ = std::clamp(camera_x_, x - 724 - extra_, x - 300);
    camera_y_ = std::clamp(camera_y_, y - 518, y - 250);
    ClampCamera();
    CursorToPointer();
}

void MapView::Point(float x, float y, bool over_ui) {
    pointed_ = scroll_ = true, over_ui_ = over_ui;
    pointer_x_ = x, pointer_y_ = y;
    CursorToPointer();
}

MapView::CityLook MapView::Look(const SaveHero& hero, const WorldMap& map, const std::string& code) const {
    CityLook look;
    for (const SaveBytes<12>& entry : hero.places) {
        if (Code(entry.data()) != code) continue;
        look.state = entry[5] != 0 ? 4 : entry[4] != 0 ? 3 : 2;
        look.castle = entry[6] == 1;
    }
    if (hero.level < map.places.at(code).level) look.state = 1;
    return look;
}

// [Read] vf03 of cFeatureCity (0x001d9c00), cFeatureRuin (0x001db350) and cFeatureWaypoint (0x001db868).
SDL_FRect MapView::Area(const SaveHero& hero, const WorldMap& map, const std::string& code) const {
    const MapPlace& place = map.places.at(code);
    const float x = static_cast<float>(place.x), y = static_cast<float>(place.y);
    if (place.kind == PlaceKind::City) {
        if (Look(hero, map, code).castle) return {x - 49, y - 69, 100, 100};
        return {x - 31, y - 46, 64, 64};
    }
    if (place.kind == PlaceKind::Ruin) return {x - 32, y - 45, 64, 64};
    return {x - 14, y - 23, 28, 28};
}

std::string MapView::Hovered(const SaveHero& hero, const WorldMap& map) const {
    if (pointed_ && over_ui_) return {};
    std::string best;
    float nearest = 1e12f;
    for (const auto& [code, place] : map.places) {
        if (!PlaceVisible(hero, map, code)) continue;
        const SDL_FRect area = Area(hero, map, code);
        if (cursor_x_ < area.x || cursor_y_ < area.y || cursor_x_ >= area.x + area.w || cursor_y_ >= area.y + area.h) {
            continue;
        }
        const float dx = cursor_x_ - static_cast<float>(place.x), dy = cursor_y_ - static_cast<float>(place.y);
        if (dx * dx + dy * dy < nearest) best = code, nearest = dx * dx + dy * dy;
    }
    return best;
}

// [Read] 0x00134050: with a push the cursor moves and at the margins drags the map; without, it goes to the nearest
// place among those on screen (0x00171628).
void MapView::Steer(double seconds, float x, float y, const SaveHero& hero, const WorldMap& map) {
    const float dt = static_cast<float>(seconds);
    if (x != 0 || y != 0) pointed_ = false;
    if (pointed_) {  // neither margins nor the pull of the places: the cursor is where the pointer is
        if (scroll_) {
            const Edge edge = ScrollEdge(pointer_x_, pointer_y_, Width(), 768);
            camera_x_ += static_cast<float>(edge.x) * kEdgeSpeed * dt;
            camera_y_ += static_cast<float>(edge.y) * kEdgeSpeed * dt;
            ClampCamera();
        }
        CursorToPointer();
        return;
    }
    if (x != 0 || y != 0) {
        cursor_x_ += x * kUnit * dt;
        cursor_y_ += y * kUnit * dt;
        camera_x_ += std::min(0.0f, cursor_x_ - camera_x_ - kLeft) + std::max(0.0f, cursor_x_ - camera_x_ - kRight - extra_);
        camera_y_ += std::min(0.0f, cursor_y_ - camera_y_ - kTop) + std::max(0.0f, cursor_y_ - camera_y_ - kBottom);
        ClampCamera();
    } else {
        const MapPlace* target = nullptr;
        float nearest = 1e12f;
        for (const auto& [code, place] : map.places) {
            const float sx = static_cast<float>(place.x) - camera_x_, sy = static_cast<float>(place.y) - camera_y_;
            if (sx < kLeft || sx > kRight + extra_ || sy < kTop || sy > kBottom || !PlaceVisible(hero, map, code)) continue;
            const float dx = static_cast<float>(place.x) - cursor_x_, dy = static_cast<float>(place.y) - cursor_y_;
            if (dx * dx + dy * dy < nearest) target = &place, nearest = dx * dx + dy * dy;
        }
        if (target) {
            const float step = kSnap * dt;
            cursor_x_ += std::clamp(static_cast<float>(target->x) - cursor_x_, -step, step);
            cursor_y_ += std::clamp(static_cast<float>(target->y) - cursor_y_, -step, step);
        }
    }
    cursor_x_ = std::clamp(cursor_x_, camera_x_ + kLeft, camera_x_ + kRight + extra_);
    cursor_y_ = std::clamp(cursor_y_, camera_y_ + kTop, camera_y_ + kBottom);
}

// The smoke and sparks of the places ([Read] 0x001d9550, 0x001db108, 0x001db5e8).
void MapView::Advance(double seconds, const SaveHero& hero, const WorldMap& map, const MapMarks& marks) {
    time_ += seconds;
    const int now = static_cast<int>(time_ * 1000);
    std::set<std::string> wanted;
    const auto light = [&](const std::string& key, const char* name, int x, int y) {
        wanted.insert(key);
        if (!emitters_.count(key)) emitters_[key] = particles_.Create(name, x, y, now);
    };
    for (const auto& [code, place] : map.places) {
        if (!PlaceVisible(hero, map, code)) continue;
        if (place.kind == PlaceKind::City) {
            if (Look(hero, map, code).state == 4) {
                light(code + "s0", "SmallSmoke", place.x + 10, place.y - 15);
                light(code + "f0", "SmallFire", place.x + 10, place.y - 5);
                light(code + "s1", "SmallSmoke", place.x - 10, place.y - 30);
                light(code + "f1", "SmallFire", place.x - 10, place.y - 20);
            }
            if (marks.targets.count(code)) light(code + "q", "RuinSparkle1", place.x, place.y);
        } else if (place.kind == PlaceKind::Ruin) {
            const bool done = std::any_of(hero.more_ruins.begin(), hero.more_ruins.end(),
                                          [&code](const auto& entry) { return Code(entry.data()) == code; });
            if (done) light(code + "d", "SmallSmoke", place.x, place.y);
            else if (marks.targets.count(code)) light(code + "q", "RuinSparkle0", place.x, place.y);
        } else if (marks.targets.count(code)) {
            light(code + "q", "RuinSparkle0", place.x, place.y);
        }
    }
    std::erase_if(emitters_, [&](const auto& emitter) {
        if (wanted.count(emitter.first)) return false;
        particles_.Stop(emitter.second);
        return true;
    });
    Announce(hero, map, now);
    now_ = now;
    for (Notice& notice : notices_) {
        const auto place = map.places.find(notice.place);
        if (place == map.places.end()) continue;
        notice.x = static_cast<float>(place->second.x);
        notice.y = static_cast<float>(place->second.y);
        notice.start = now;
        particles_.Create(notice.effect, place->second.x, place->second.y, now);
        if (!notice.text.empty()) rising_.push_back(notice);
    }
    notices_.clear();
    std::erase_if(rising_, [now](const Notice& notice) { return now - notice.start > 2000; });
    particles_.Update(now);
}

// [Read] QUEST_ENCOUNTER_ADD and REMOVE (0x00172d38) and QUEST_ADD_RUIN (0x001722c8): particles on the point and a
// sound. Here the hero's list is compared with the previous one, whatever call changed it.
void MapView::Announce(const SaveHero& hero, const WorldMap& map, int now) {
    std::set<std::string> monsters, ruins;
    for (const auto& entry : hero.encounters) monsters.insert(std::string(entry.begin(), entry.begin() + 4));
    for (const auto& entry : hero.ruins) ruins.insert(Code(entry.data()));
    if (announced_hero_ == hero.name) {
        const auto play = [&](const std::string& code, const char* effect, const char* sound) {
            const auto road = encounter_roads_.find(code);
            if (road == encounter_roads_.end()) return;
            const auto a = map.places.find(road->second.first), b = map.places.find(road->second.second);
            if (a == map.places.end() || b == map.places.end()) return;
            particles_.Create(effect, (a->second.x + b->second.x) / 2, (a->second.y + b->second.y) / 2, now);
            sounds_.push_back(sound);
        };
        for (const std::string& code : monsters) {
            if (!announced_monsters_.count(code)) play(code, "NewEncounter", "snd_addencounter");
        }
        for (const std::string& code : announced_monsters_) {
            if (!monsters.count(code)) play(code, "RemoveEncounter", "snd_removeencounter");
        }
        for (const std::string& code : ruins) {
            const auto place = map.places.find(code);
            if (announced_ruins_.count(code) || place == map.places.end()) continue;
            particles_.Create("NewRuin", place->second.x, place->second.y, now);
            sounds_.push_back("snd_addruin");
        }
    }
    announced_hero_ = hero.name;
    announced_monsters_ = std::move(monsters);
    announced_ruins_ = std::move(ruins);
}

// [Read] end of 0x001376e0: the arrow goes back and forth between 40 and 73 points from the node, two counter points
// per drawing.
void MapView::DrawArrows(Graphics& graphics, float x, float y, const std::vector<float>& angles) const {
    const float radius = static_cast<float>((static_cast<int>(time_ * 50) * 2 % 68) / 2 + 40);
    for (const float angle : angles) {
        const float cx = x - camera_x_ + radius * std::sin(angle), cy = y - camera_y_ - radius * std::cos(angle);
        graphics.Tinted("bmp_skin_battlemisc", {480, 0, 32, 32}, {cx - 12, cy - 12, 24, 24}, {255, 255, 255, 140},
                        angle * 180.0 / 3.14159265);
    }
}

void MapView::Figure(Graphics& graphics, const std::string& id, SpriteAnimationType type, float x, float y,
                     float angle) {
    const auto sprite = sprites_.find(id);
    const cSpriteAnimation* animation = sprite == sprites_.end() ? nullptr : sprite->second.Find(type);
    if (!animation) return;
    const SpriteQuad quad = SpriteQuadAt(*animation, angle, static_cast<int>(time_ * 1000));
    graphics.Sheet(Slashes(sprite->second.file),
                   {static_cast<float>(quad.source_x), static_cast<float>(quad.source_y),
                    static_cast<float>(quad.source_w), static_cast<float>(quad.source_h)},
                   {x + static_cast<float>(quad.off_x), y + static_cast<float>(quad.off_y),
                    static_cast<float>(quad.width), static_cast<float>(quad.height)});
}

// The globes advance at equal distances along the whole polyline; each leaves a few sparks. There is no state to keep:
// everything comes from time.
void MapView::DrawGlowPath(Graphics& graphics, const std::vector<SDL_FPoint>& points) const {
    constexpr float kSpacing = 19, kSpeed = 60;  // points, points per second
    std::vector<float> ends{0};
    for (std::size_t i = 1; i < points.size(); ++i) {
        ends.push_back(ends.back() + std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y));
    }
    const float length = ends.back(), time = static_cast<float>(time_);
    if (length <= 0) return;
    // The point at `s` from the start.
    const auto at = [&](float s) {
        std::size_t i = 1;
        while (i + 1 < ends.size() && ends[i] < s) ++i;
        const float part = ends[i] > ends[i - 1] ? (s - ends[i - 1]) / (ends[i] - ends[i - 1]) : 0;
        return SDL_FPoint{points[i - 1].x + (points[i].x - points[i - 1].x) * part,
                          points[i - 1].y + (points[i].y - points[i - 1].y) * part};
    };
    const auto glow = [&](const char* texture, SDL_FPoint p, float side, const std::array<float, 4>& colour) {
        graphics.Glow(texture, {p.x - side / 2, p.y - side / 2, side, side}, colour, true);
    };
    // The slots are counted from the destination, which stays still: counted from the hero, while travelling they would
    // add their pace to the lights'.
    for (float left = kSpacing - std::fmod(time * kSpeed, kSpacing); left < length; left += kSpacing) {
        const float s = length - left;
        // Fades in and out at the ends.
        const float fade = std::clamp(std::min(s, length - s) / 24, 0.0f, 1.0f);
        const SDL_FPoint head = at(s);
        // The shadow underneath sets the globe apart even from the light areas of the map.
        graphics.SoftDot(head.x, head.y, 4.5f, {20, 0, 40, static_cast<Uint8>(190 * fade)});
        glow("Assets/Particles/Sparkle.png", head, 12, {0.72f, 0.82f, 1.0f, fade});
        glow("Assets/Particles/Sparkle.png", head, 7.5f, {1.0f, 1.0f, 1.0f, fade});
        // The sparks of the tail: smaller and fainter, scattered sideways.
        for (int i = 1; i <= 3; ++i) {
            const float back = s - 3.5f * static_cast<float>(i);
            if (back <= 0) break;
            SDL_FPoint p = at(back);
            const float phase = time * 9 + static_cast<float>(i) * 2.1f + std::floor((left + time * kSpeed) / kSpacing + 0.5f);
            p.x += std::sin(phase) * 1.6f, p.y += std::cos(phase * 1.3f) * 1.6f;
            const float weak = fade * (1 - 0.25f * static_cast<float>(i)) * (0.7f + 0.3f * std::sin(phase * 1.7f));
            const float size = 1 - 0.22f * static_cast<float>(i - 1);
            graphics.SoftDot(p.x, p.y, 2.9f * size, {255, 255, 255, static_cast<Uint8>(255 * std::clamp(weak * 1.3f, 0.0f, 1.0f))});
            glow("Assets/Particles/Flare.png", p, 11 * size, {0.85f, 0.9f, 1.0f, weak});
        }
    }
}

void MapView::Draw(Graphics& graphics, const SaveHero& hero, const WorldMap& map, const MapMarks& marks,
                   const Walker& walker, const std::vector<std::string>& route, bool travelling,
                   bool ahead, const std::string& hovered, const std::function<std::string(const std::string&)>& name) {
    const float cx = std::floor(camera_x_), cy = std::floor(camera_y_);
    const int ms = static_cast<int>(time_ * 1000);
    hero_x_ = walker.x, hero_y_ = walker.y;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            const SDL_FRect tile{column * 512 - cx, row * 512 - cy, 512, 512};
            if (tile.x >= Width() || tile.y >= 768 || tile.x + 512 <= 0 || tile.y + 512 <= 0) continue;
            graphics.Cover("Assets/Graphics/Map" + std::to_string(row) + std::to_string(column) + ".jpg", tile);
        }
    }

    // [Read] 0x001daf60: black and thin; the indicated path thick, while travelling red ([Hypothesis] which state).
    const auto road = [&](const std::string& from, const std::string& to, SDL_Color colour, float width) {
        const MapPlace &a = map.places.at(from), &b = map.places.at(to);
        graphics.Line(a.x - cx, a.y - cy, b.x - cx, b.y - cy, colour, width);
    };
    for (const auto& [from, to] : map.roads) {
        if (PlaceVisible(hero, map, from) && PlaceVisible(hero, map, to)) road(from, to, {0, 0, 0, 255}, 1.6f);
    }
    std::vector<SDL_FPoint> points;
    if (glow_path_) {
        for (const std::string& code : route) {
            const MapPlace& place = map.places.at(code);
            points.push_back({place.x - cx, place.y - cy});
        }
        // The trail starts from where the hero is, without skipping the place they are walking to. On the last leg the
        // path has only one place: with the hero in front it still makes a line.
        if (travelling && !points.empty()) {
            if (!ahead) points.erase(points.begin());
            points.insert(points.begin(), {walker.x - cx, walker.y - cy});
        }
    }
    if (points.size() > 1) {
        DrawGlowPath(graphics, points);
    } else {
        for (std::size_t i = 0; i + 1 < route.size(); ++i) {
            // At the user's request the path stays black while travelling too (in the emulator there is no
            // highlighting).
            road(route[i], route[i + 1], {0, 0, 0, 255}, 2.6f);
        }
    }

    const auto piece = [&](float sx, float sy, float w, float h, float x, float y) {
        graphics.Sheet(kSites, {sx, sy, w, h}, {x - cx, y - cy, w, h});
    };
    // The name, centred and kept at least 60 points from the map's edges.
    const auto label = [&](const char* font, const std::string& code, float x, float y) {
        const std::string text = name(code);
        const float half = static_cast<float>(graphics.Width(font, text) / 2);
        x = std::clamp(x, half + 60, 2048 - 60 - half);
        graphics.Text(font, text, static_cast<int>(x - cx), static_cast<int>(y - cy), kTextCenter);
    };

    for (const auto& [code, place] : map.places) {
        if (!PlaceVisible(hero, map, code)) continue;
        const float x = static_cast<float>(place.x), y = static_cast<float>(place.y);
        const SDL_FRect area = Area(hero, map, code);
        if (area.x - cx > Width() + 200 || area.y - cy > 968 || area.x - cx < -200 || area.y - cy < -200) continue;
        if (place.kind == PlaceKind::City) {
            // [Read] 0x001d9c50; the flag changes frame every 150 ms.
            const CityLook look = Look(hero, map, code);
            const float flag = static_cast<float>((ms / 150) % 4);
            const float line = 100 + 64.0f * static_cast<float>(city_types_[code]);
            float drop = 0;
            if (look.castle) {
                if (look.state == 2) piece(0, 0, 100, 100, area.x, area.y);
                if (look.state == 3) piece(100 + 100 * flag, 0, 100, 100, area.x, area.y);
                if (look.state == 2 || look.state == 3) drop = 20;
            } else {
                const float column = look.state == 1 ? 0 : look.state == 2 ? 64 : look.state == 3 ? 128 + 64 * flag : 384;
                piece(column, look.state == 4 ? 100 : line, 64, 64, area.x, area.y);
                drop = 12;
            }
            label("font_quest_large", code, x, y + drop + (code == hero.location ? 12 : 0));
        } else if (place.kind == PlaceKind::Ruin) {
            const int icon = ruin_icons_[code];
            const bool done = std::any_of(hero.more_ruins.begin(), hero.more_ruins.end(),
                                          [&](const auto& entry) { return Code(entry.data()) == code; });
            piece((icon % 4) * 128.0f + (done ? 64 : 0), (icon / 4) * 64.0f + 228, 64, 64, area.x, area.y);
            label("font_quest_medium", code, x, y - 50);
        } else {
            // [Read] 0x001db890: the little flag has four frames of 140 ms.
            const int frame = (ms / 140) % 4;
            piece(static_cast<float>(waypoint_types_[code] * 112 + frame * 28), 484, 28, 28, area.x, area.y);
            if (code == hovered && code != hero.location) label("font_quest_small", code, x, y + 12);
        }
    }

    // [Read] 0x001da2b0: the monster halfway along its road, with the `wait` animation (which pulses).
    for (const auto& entry : hero.encounters) {
        const std::string code(entry.begin(), entry.begin() + 4);
        const auto ends = encounter_roads_.find(code);
        if (ends == encounter_roads_.end()) continue;
        const auto a = map.places.find(ends->second.first), b = map.places.find(ends->second.second);
        if (a == map.places.end() || b == map.places.end()) continue;
        Figure(graphics, encounter_sprites_[code], SpriteAnimationType::Wait,
               static_cast<float>((a->second.x + b->second.x) / 2) - cx,
               static_cast<float>((a->second.y + b->second.y) / 2) - cy, 3.14159265f);
    }

    // [Read] 0x001da518: first the mount, then the hero in the saddle.
    // [Verified in memory] on a city the figure is 32 points below the place (Vespaio: 737 -> 769); [Hypothesis] the
    // same offset on ruins, nodes and while travelling (the user sees it below the roads and places).
    constexpr float kHeroDrop = 32;
    const auto figures = hero_sprites_.find(hero.profession);
    if (figures != hero_sprites_.end() && !figures->second.empty()) {
        const std::size_t variant = static_cast<std::size_t>(std::max(0, static_cast<int>(hero.portrait_variant)));
        const std::string& figure = figures->second[variant < figures->second.size() ? variant : 0];
        const bool mounted = hero.mount >= 0 && hero.mount < static_cast<int>(hero.mounts.size());
        if (mounted) {
            Figure(graphics, MonsterSprite(hero.mounts[static_cast<std::size_t>(hero.mount)].code),
                   SpriteAnimationType::Walk, walker.x - cx, walker.y + kHeroDrop - cy, walker.angle);
        }
        Figure(graphics, figure, mounted ? SpriteAnimationType::Ride : SpriteAnimationType::Walk, walker.x - cx,
               walker.y + kHeroDrop - cy, walker.angle);
    }

    // [Read] 0x001d9550: the signals oscillate by 20 points, one every 25 ms.
    const int step = (ms / 25) % 40;
    const float bob = static_cast<float>(step <= 20 ? step : 40 - step);
    for (const auto& [code, marker] : marks.cities) {
        if (marker == MapMarker::None || !PlaceVisible(hero, map, code)) continue;
        const MapPlace& place = map.places.at(code);
        const CityLook look = Look(hero, map, code);
        const float lift = look.castle ? (look.state == 2 || look.state == 3 ? bob - 80 : 0) : bob - 70;
        const float x = static_cast<float>(place.x - 6), y = static_cast<float>(place.y) + lift;
        switch (marker) {
            case MapMarker::Main: piece(448, 100, 16, 32, x, y); break;
            case MapMarker::Side: piece(468, 100, 16, 32, x, y); break;
            case MapMarker::Again: piece(488, 100, 12, 24, x, y); break;
            case MapMarker::Locked: piece(468, 135, 16, 32, x, y); break;
            case MapMarker::Rumor: piece(448, 135, 18, 28, x, y); break;
            case MapMarker::None: break;
        }
    }

    for (const ParticleQuad& quad : particles_.Quads()) {
        const float x = quad.x - cx, y = quad.y - cy;
        if (x < -64 || y < -64 || x > Width() + 64 || y > 832) continue;
        graphics.Glow("Assets/Particles/" + quad.definition->texture, {x - quad.side / 2, y - quad.side / 2, quad.side, quad.side},
                      quad.color, quad.definition->additive);
    }
    // 20 points up in 2 s, and the writing stays inside the screen.
    for (const Notice& notice : rising_) {
        const float age = static_cast<float>(now_ - notice.start) / 2000;
        const float x = std::clamp(notice.x - cx, 200.0f, Width() - 200), y = std::clamp(notice.y - cy, 50.0f, 718.0f);
        graphics.Text(notice.font, notice.text, static_cast<int>(x), static_cast<int>(y - 20 * age), kTextCenter,
                      age > 0.5f ? std::max(0.0f, 2 - 2 * age) : 1.0f);
    }
}

// [Read] end of 0x001366b0: cell 85x106 of Cities.jpg, drawn 102x130 at (x-8, y-8). The index is the `icon` attribute
// of cities, ruins and nodes ([Verified in memory] for ruins and nodes).
void MapView::DrawPicture(Graphics& graphics, const std::string& code, float x, float y) const {
    const auto found = pictures_.find(code);
    if (found == pictures_.end()) return;
    graphics.Sheet("Assets/Graphics/Cities.jpg",
                   {static_cast<float>(found->second % 6 * 85), static_cast<float>(found->second / 6 * 106), 85, 106},
                   {x - 8, y - 8, 102, 130});
}

// [Read] `img_gpcursor`: eight frames of 125 ms, 64x64.
void MapView::DrawCursor(Graphics& graphics) const {
    if (pointed_ && over_ui_) return;  // the arrow is shown instead
    const std::string frame = "img_gpcursor" + std::to_string((static_cast<int>(time_ * 1000) / 125) % 8);
    graphics.Draw(DrawImage{frame, static_cast<int>(cursor_x_ - std::floor(camera_x_)) - 32,
                            static_cast<int>(cursor_y_ - std::floor(camera_y_)) - 32, 64, 64});
}

}  // namespace wargstone::port
