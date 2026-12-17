// Effetti speciali (`Assets/Effects/*.xml`), gestiti da cSpecialEffectManager (RTTI). I nomi di metodi e campi sono
// nostri. Il modulo calcola cosa disegnare: il disegno vero e le particelle restano a chi lo usa.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

// [Letta] 0x001b0140: ordine dei parametri di `Initialize` e `Animate`.
enum EffectParameter {
    kSourceX, kSourceY, kSourceW, kSourceH, kDestX, kDestY, kDestW, kDestH, kAlpha, kRotation, kColorR, kColorG,
    kColorB, kEffectParameters
};

struct EffectKey {
    int value = 0;     // alpha e colori in 0..255
    float angle = 0;   // solo per `rotation`, in radianti
    float time = 0;    // secondi dall'inizio dell'effetto
    bool linear = false;  // altrimenti `discrete`: il valore cambia allo scadere del tempo
};

struct EffectChild {
    std::string name;
    bool particle = false;
    bool global = false;  // position="global": resta dov'è nato
    int x = 0, y = 0;
    float time = 0, duration = 0;
};

struct cSpecialEffect {
    std::string name;
    std::string bitmap;  // identificatore `bmp_...`, vuoto se l'effetto non disegna
    float duration = 0;
    std::array<EffectKey, kEffectParameters> initial{};
    std::array<std::vector<EffectKey>, kEffectParameters> keys;
    std::vector<EffectChild> children;

    // [Letta] 0x001b0e70 / 0x001b0f18: valore di un parametro dopo `seconds` secondi.
    int ValueAt(int parameter, float seconds) const;
    float AngleAt(float seconds) const;
};

// Un rettangolo da disegnare: [Letta] 0x001b0fa8.
struct EffectQuad {
    const cSpecialEffect* effect = nullptr;
    int source_x = 0, source_y = 0, source_w = 0, source_h = 0;
    int x = 0, y = 0, width = 0, height = 0;
    float angle = 0;
    int red = 0, green = 0, blue = 0, alpha = 0;
};

class cEffectRenderer {
public:
    virtual ~cEffectRenderer() = default;
    virtual void Draw(const EffectQuad& quad) = 0;
    // Sistema di particelle: crea un emettitore (restituisce un identificatore non nullo), lo sposta, lo ferma.
    virtual int CreateParticles(const std::string& name, int x, int y) = 0;
    virtual void MoveParticles(int handle, int x, int y) = 0;
    virtual void StopParticles(int handle) = 0;
};

class cSpecialEffectManager {
public:
    // Aggiunge un effetto dal documento XML; restituisce false se non è un effetto.
    bool Add(const XmlElement& document);
    // Tutti i file `.xml` di una cartella (0x001b1690). Restituisce quanti ne ha letti.
    int LoadDirectory(const std::string& directory);
    const cSpecialEffect* Find(const std::string& name) const;
    // Aggiunta del porting: una copia di `name`, chiamata `as`, che ritaglia il foglio da `source_x`. Prima di `Start`.
    void Variant(const std::string& name, const std::string& as, int source_x);

    // [Letta] 0x001b1c78 / 0x001b1cd8: avvia un effetto in (x, y); posto occupato dall'istanza, o -1.
    int Start(const std::string& name, int x, int y, int now);
    // [Letta] 0x001b23f8.
    void Stop(int index, cEffectRenderer& renderer);
    // [Letta] 0x001b2510: avanza e disegna tutte le istanze attive; (origin_x, origin_y) sposta tutto.
    void Update(int now, int origin_x, int origin_y, cEffectRenderer& renderer);
    bool Active(int index) const;

private:
    struct Child {
        const EffectChild* definition = nullptr;
        const cSpecialEffect* effect = nullptr;
        int state = 0;  // 0 in attesa, 1 in corso, 2 finito
        int x = 0, y = 0;
        int particles = 0;
    };
    struct Instance {
        const cSpecialEffect* effect = nullptr;  // nullptr: posto libero
        int start = 0;
        int x = 0, y = 0;
        std::vector<Child> children;
    };

    static void Release(Instance& instance, cEffectRenderer& renderer);
    static void Emit(const cSpecialEffect& effect, float seconds, int x, int y, cEffectRenderer& renderer);

    std::vector<cSpecialEffect> effects_;
    std::vector<Instance> instances_;
};

}  // namespace wargstone
