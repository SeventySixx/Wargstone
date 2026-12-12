// Figure animate (`Assets/Sprites/*.xml`): definizione, scelta dell'animazione e del fotogramma. Le classi originali
// (RTTI) sono cSpriteData (definizione), cSpriteAnimation e cSprite (istanza); i nomi di metodi e campi sono nostri.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// [Letta] 0x001dc6e8: l'attributo `type` di <Animation> diventa questo numero.
enum class SpriteAnimationType { Walk, Stand, Wait, Effect1, Effect2, Icon, Ride };

struct SpriteFrame {
    int index = 0;
    int duration = 0;  // millisecondi
    int off_x = 0;
    int off_y = 0;
    float scale = 1.0f;  // 1 se l'attributo manca
};

struct cSpriteAnimation {
    SpriteAnimationType type = SpriteAnimationType::Walk;
    int directions = 1;  // 1, 2, 4 o 8
    bool flip_xy = false;  // attributo `flipxy`: il fotogramma sceglie la colonna, la direzione la riga
    int x = 0, y = 0, width = 0, height = 0, space_x = 0, space_y = 0, origin_x = 0, origin_y = 0;  // <Position>
    std::vector<SpriteFrame> frames;

    int TotalDuration() const;
};

struct cSpriteData {
    std::string id;
    std::string file;  // percorso dell'immagine, come nel file (separatore `\`)
    std::vector<cSpriteAnimation> animations;

    // [Letta] 0x001dc690: la prima animazione di quel tipo, o nullptr.
    const cSpriteAnimation* Find(SpriteAnimationType type) const;
};

// Ritaglio dell'immagine e rettangolo di destinazione rispetto al punto della figura.
struct SpriteQuad {
    int source_x = 0, source_y = 0, source_w = 0, source_h = 0;
    int off_x = 0, off_y = 0, width = 0, height = 0;
};

// [Letta] 0x001dc108: direzione (0 .. directions-1) dall'angolo in radianti.
int SpriteDirection(float angle, int directions);
// [Letta] 0x001dc108: primo fotogramma la cui durata cumulata raggiunge `elapsed % totale` (estremo compreso).
int SpriteFrameAt(const cSpriteAnimation& animation, int elapsed);
// [Letta] 0x001dc108 e 0x001dbbf8.
SpriteQuad SpriteQuadAt(const cSpriteAnimation& animation, float angle, int elapsed);

// Istanza: [Letta] 0x001dbb10 / 0x001dbb28 / 0x001dbbc0. Cambiare animazione non azzera il tempo.
class cSprite {
public:
    explicit cSprite(const cSpriteData* data) : data_(data) {}

    void Restart(int now);
    void SetAnimation(SpriteAnimationType type);
    // Avanza il tempo fino a `now` (millisecondi) e restituisce ciò che va disegnato; vuoto senza animazione.
    std::optional<SpriteQuad> Draw(int now, float angle);

private:
    const cSpriteData* data_;
    const cSpriteAnimation* animation_ = nullptr;
    int elapsed_ = 0;
    int last_ = 0;
};

// Legge <Sprite> (figlio radice del documento); nessun valore se il file non è uno sprite.
std::optional<cSpriteData> LoadSprite(const XmlElement& document);

}  // namespace wargstone
