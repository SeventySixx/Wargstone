// Dialoghi della storia: cConversation e le sue azioni (cConversationActionTalk, Wait, End, ScriptCall; nomi originali,
// RTTI). Metodi e campi nostri. La finestra che li mostra è cConversationMenu (docs/analysis/conversations.md).
#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "BinaryXml.hpp"

namespace wargstone {

enum class ConversationActionKind { Talk, Wait, End, ScriptCall };

struct ConversationAction {
    ConversationActionKind kind = ConversationActionKind::Talk;
    // Battuta riservata agli eroi di quel sesso o di quell'età (`sex` e `age` del ritratto in `Professions`).
    bool male = false, female = false, young = false, old = false;
    int character = 0;
    std::string text;              // `[CHIAVE]` della libreria dei testi
    std::string object, function;  // ScriptCall
};

struct ConversationCharacter {
    bool present = false, player = false;
    std::string portrait, name;  // vuoti per l'eroe: li dà il salvataggio
    int portrait_index = 0;
};

class cConversation {
public:
    // [Letta] 0x001d8010 e 0x001d8898. Falso se non è un dialogo.
    bool Load(const XmlElement& document);

    const std::string& Backdrop() const { return backdrop_; }
    const std::string& TextFile() const { return text_file_; }  // con `English\`, da sostituire con la lingua
    const std::array<ConversationCharacter, 2>& Characters() const { return characters_; }
    const std::vector<ConversationAction>& Actions() const { return actions_; }

    void Start(bool male, bool young);
    // [Letta] 0x001d7f48 e 0x001d8df8: la prossima azione che vale per l'eroe; nullptr a dialogo finito.
    const ConversationAction* Next();

private:
    std::string backdrop_, text_file_;
    std::array<ConversationCharacter, 2> characters_;
    std::vector<ConversationAction> actions_;
    std::size_t next_ = 0;
    bool male_ = true, young_ = true;
};

// [Letta] 0x0010a3c0: tempi della finestra, in millisecondi.
constexpr int kConversationOpenMs = 400, kConversationPortraitMs = 200, kConversationLetterMs = 25;
constexpr int kConversationLinesPerPage = 4;  // 0x0010b038

}  // namespace wargstone
