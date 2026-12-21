// Story dialogues: cConversation and its actions (cConversationActionTalk, Wait, End, ScriptCall; original names,
// RTTI). Methods and fields are ours. The window that shows them is cConversationMenu (docs/public/TECHNICAL_NOTES.md).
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
    // Line reserved for heroes of that sex or that age (`sex` and `age` of the portrait in `Professions`).
    bool male = false, female = false, young = false, old = false;
    int character = 0;
    std::string text;              // `[KEY]` of the text library
    std::string object, function;  // ScriptCall
};

struct ConversationCharacter {
    bool present = false, player = false;
    std::string portrait, name;  // empty for the hero: the save gives them
    int portrait_index = 0;
};

class cConversation {
public:
    // [Read] 0x001d8010 and 0x001d8898. False if it is not a dialogue.
    bool Load(const XmlElement& document);

    const std::string& Backdrop() const { return backdrop_; }
    const std::string& TextFile() const { return text_file_; }  // with `English\`, to be replaced with the language
    const std::array<ConversationCharacter, 2>& Characters() const { return characters_; }
    const std::vector<ConversationAction>& Actions() const { return actions_; }

    void Start(bool male, bool young);
    // [Read] 0x001d7f48 and 0x001d8df8: the next action that applies to the hero; nullptr when the dialogue is over.
    const ConversationAction* Next();

private:
    std::string backdrop_, text_file_;
    std::array<ConversationCharacter, 2> characters_;
    std::vector<ConversationAction> actions_;
    std::size_t next_ = 0;
    bool male_ = true, young_ = true;
};

// [Read] 0x0010a3c0: window timings, in milliseconds.
constexpr int kConversationOpenMs = 400, kConversationPortraitMs = 200, kConversationLetterMs = 25;
constexpr int kConversationLinesPerPage = 4;  // 0x0010b038

}  // namespace wargstone
