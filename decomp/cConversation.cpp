#include "cConversation.hpp"

#include <cstdlib>
#include <map>

namespace wargstone {

bool cConversation::Load(const XmlElement& document) {
    const XmlElement* root = document.Child("Conversation");
    if (!root) return false;
    // sesso, età (0 = qualsiasi, 1 = il primo, 2 = il secondo)
    static const std::map<std::string, std::pair<int, int>> talks = {
        {"talk", {0, 0}},          {"talk_male", {1, 0}},      {"talk_female", {2, 0}},
        {"talk_young", {0, 1}},    {"talk_old", {0, 2}},       {"talk_youngmale", {1, 1}},
        {"talk_oldmale", {1, 2}},  {"talk_youngfemale", {2, 1}}, {"talk_oldfemale", {2, 2}}};
    *this = cConversation();
    for (const XmlElement& node : root->children) {
        if (node.name == "Text") {
            text_file_ = node.Attribute("file");
        } else if (node.name == "Backdrop") {
            backdrop_ = node.Attribute("file");
        } else if (node.name == "Character") {
            const int index = std::atoi(node.Attribute("index").c_str());
            if (index < 0 || index > 1) continue;
            ConversationCharacter& character = characters_[static_cast<std::size_t>(index)];
            character.present = true;
            character.player = node.Attribute("type") == "player";
            character.portrait = node.Attribute("portrait");
            character.portrait_index = std::atoi(node.Attribute("portraitindex").c_str());
            character.name = node.Attribute("name");
        } else if (node.name == "Actions") {
            for (const XmlElement& child : node.children) {
                if (child.name != "Action") continue;
                const std::string type = child.Attribute("type");
                ConversationAction action;
                if (const auto talk = talks.find(type); talk != talks.end()) {
                    action.male = talk->second.first == 1;
                    action.female = talk->second.first == 2;
                    action.young = talk->second.second == 1;
                    action.old = talk->second.second == 2;
                    action.character = std::atoi(child.Attribute("character").c_str());
                    action.text = child.Attribute("text");
                } else if (type == "wait") {
                    action.kind = ConversationActionKind::Wait;
                } else if (type == "end") {
                    action.kind = ConversationActionKind::End;
                } else if (type == "scriptcall") {
                    action.kind = ConversationActionKind::ScriptCall;
                    action.object = child.Attribute("object");
                    action.function = child.Attribute("function");
                } else {
                    continue;  // il gioco ignora i tipi sconosciuti
                }
                actions_.push_back(std::move(action));
            }
        }
    }
    return true;
}

void cConversation::Start(bool male, bool young) {
    male_ = male;
    young_ = young;
    next_ = 0;
}

const ConversationAction* cConversation::Next() {
    while (next_ < actions_.size()) {
        const ConversationAction& action = actions_[next_++];
        if ((action.male && !male_) || (action.female && male_) || (action.young && !young_) ||
            (action.old && young_)) {
            continue;
        }
        return &action;
    }
    return nullptr;
}

}  // namespace wargstone
