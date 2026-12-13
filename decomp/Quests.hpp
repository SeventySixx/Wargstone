// Missioni: dati (Assets/Quests/*.xml, classe originale cQuest), disponibilità e registro nel salvataggio.
// Gli script Lua che le fanno avanzare non sono ancora eseguiti.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "BattleSetup.hpp"
#include "HeroSave.hpp"

namespace wargstone {

// Un elemento Battle della missione: il mostro e le sue modifiche.
struct QuestBattle {
    std::string monster, name_tag;      // name_tag vuoto = nome del mostro
    std::array<int, 7> skills{};        // Add: abilità in più, nell'ordine di +0x34
    int level = 0, life = 0;            // Add
    std::vector<std::string> items, spells;
};

// Un campo vuoto non pone condizioni.
struct QuestData {
    std::string code, name_tag, location;
    int min_level = 0, max_level = 0, repeat = 0;  // repeat: successi dopo cui sparisce; 0 = sempre
    std::array<std::string, 3> done_quests;
    std::string not_done_quest, not_active_quest;
    std::array<std::string, 2> companions;
    std::string not_companion, item, not_item, award, not_award;
    bool can_abandon = false;
    bool important = false;       // +0x15: in testa all'elenco della città
    int icon = 0;                 // `Data icon`: img_qbutt0..2 nell'elenco della città
    std::string description_tag;  // chiave del testo
    std::vector<QuestBattle> battles;  // nell'ordine dell'indice di QUEST_BATTLE
};

std::optional<QuestData> LoadQuestData(const std::string& path);

// [Letta] 0x00166268 (battaglia di tipo 1): il mostro con le modifiche della missione; poi, se lo script lo chiede e
// il mostro è sotto il livello dell'eroe, cresce fino a quello.
std::optional<Combatant> QuestOpponent(BattleSetup& setup, const QuestBattle& battle, int hero_level, bool scale);

constexpr std::size_t kActiveQuests = 4;

int QuestTries(const SaveHero& hero, const std::string& code);  // concluse, riuscite o no
int QuestDone(const SaveHero& hero, const std::string& code);   // riuscite
bool QuestActive(const SaveHero& hero, const std::string& code);

// [Letta] 0x0019fda8: la città `location` offre la missione? Con ignore_min_level (l'elenco della città) compaiono
// anche quelle di livello troppo alto. Il difetto di `not_award` è riprodotto (docs/GAME_BUGS.md).
bool QuestAvailable(const QuestData& quest, const SaveHero& hero, const std::string& location, bool ignore_min_level = false);

// [Letta] 0x00193530: la missione entra fra quelle in corso (al massimo 4).
bool AcceptQuest(SaveHero& hero, const std::string& code);
// [Letta] 0x00193908 (riuscita) e 0x00193780 (abbandono): esce da quelle in corso e si conta nel registro.
void FinishQuest(SaveHero& hero, const std::string& code, bool success);

// [Letta] 0x00187cd0 / 0x00187c68: i valori di QUEST_SAVE_INT, in fila per le missioni in corso: un byte, oppure 0xff
// e quattro byte per i valori da 255 in su.
std::vector<std::int32_t> ReadQuestState(const SaveHero& hero, std::size_t count);
bool WriteQuestState(SaveHero& hero, const std::vector<std::int32_t>& values);

}  // namespace wargstone
