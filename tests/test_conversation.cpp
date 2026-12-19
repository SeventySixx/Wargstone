// Dialogues (cConversation): conditions on the hero and reading of all files.
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cConversation.hpp"

using namespace wargstone;

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::printf("line %d: %s\n", __LINE__, #condition); std::exit(1); } \
    } while (0)

int main() {
    const std::filesystem::path folder = "analysis/pak/Assets/Conversations";
    if (!std::filesystem::exists(folder)) {
        std::printf("data not extracted: check skipped\n");
        return 0;
    }
    cConversation talk;
    CHECK(talk.Load(*LoadBinaryXml((folder / "Conv_Q0I2a.xml").string())));
    CHECK(talk.Characters()[0].player && talk.Characters()[1].name == "[Conv_Q0I2a_NAME1]");
    talk.Start(false, false);  // non-young heroine
    const ConversationAction* first = talk.Next();
    CHECK(first && first->text == "[Conv_Q0I2a_0003]" && first->character == 1);
    CHECK(talk.Next()->kind == ConversationActionKind::Wait);
    CHECK(talk.Next()->text == "[Conv_Q0I2a_0007]");

    int files = 0, lines = 0, calls = 0, uneven = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".xml") continue;
        const auto document = LoadBinaryXml(entry.path().string());
        CHECK(document);
        cConversation any;
        if (!any.Load(*document)) continue;
        ++files;
        int heard[4] = {0, 0, 0, 0};
        for (int hero = 0; hero < 4; ++hero) {
            any.Start(hero & 1, hero & 2);
            const ConversationAction* last = nullptr;
            while (const ConversationAction* action = any.Next()) {
                last = action;
                if (action->kind == ConversationActionKind::Talk) ++heard[hero];
                if (action->kind == ConversationActionKind::ScriptCall && hero == 0) ++calls;
                if (action->kind == ConversationActionKind::End) break;
            }
            if (!last || last->kind != ConversationActionKind::End) {
                std::printf("without end: %s\n", entry.path().filename().string().c_str());
            }
        }
        lines += heard[0];
        uneven += heard[0] != heard[1] || heard[0] != heard[2] || heard[0] != heard[3];
    }
    std::printf("dialogues %d, lines %d, script calls %d, with different lines per hero %d\n", files, lines,
                calls, uneven);
    CHECK(files > 200);
    return 0;
}
