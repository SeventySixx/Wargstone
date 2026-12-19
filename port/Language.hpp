// Aggiunta del porting: la lingua scelta. I dati del disco ne hanno cinque, ognuna nella sua cartella; i pochi testi del
// porting (menu F1) sono qui, con la chiave in inglese.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <map>
#include <string>

namespace wargstone::port {

struct LanguageInfo {
    const char* folder;  // la cartella in `pak/` e `png/`
    const char* code;    // ISO 639-1, come la dà il sistema
    const char* name;    // nella lingua stessa
};

inline constexpr std::array<LanguageInfo, 5> kLanguages{{{"English", "en", "English"},
                                                         {"French", "fr", "Français"},
                                                         {"German", "de", "Deutsch"},
                                                         {"Italian", "it", "Italiano"},
                                                         {"Spanish", "es", "Español"}}};

inline std::size_t& Language() {
    static std::size_t current = 0;
    return current;
}
inline std::string LanguageFolder() { return kLanguages[Language()].folder; }

// La lingua del sistema operativo fra le cinque; altrimenti l'inglese.
inline std::size_t SystemLanguage() {
    std::size_t found = 0;
    int count = 0;
    if (SDL_Locale** locales = SDL_GetPreferredLocales(&count)) {
        bool matched = false;
        for (int i = 0; i < count && !matched; ++i) {
            for (std::size_t n = 0; n < kLanguages.size(); ++n) {
                if (std::string(locales[i]->language) == kLanguages[n].code) found = n, matched = true;
            }
        }
        SDL_free(locales);
    }
    return found;
}

// Il testo del porting nella lingua scelta; `key` è quello inglese.
inline std::string Tr(const std::string& key) {
    // francese, tedesco, italiano, spagnolo
    static const std::map<std::string, std::array<const char*, 4>> kTexts{
        {"Options", {"Options", "Optionen", "Opzioni", "Opciones"}},
        {"Extras", {"Extras", "Extras", "Migliorie", "Mejoras"}},
        {"16:9 dialogues", {"Dialogues 16:9", "Dialoge 16:9", "Dialoghi 16:9", "Diálogos 16:9"}},
        {"Off", {"Non", "Aus", "Off", "No"}},
        {"Original art", {"D'origine", "Originale", "Originali", "Originales"}},
        {"Remastered", {"Remastérisés", "Überarbeitet", "Rimasterizzati", "Remasterizados"}},
        {"16:9 only", {"16:9 seulement", "nur 16:9", "solo in 16:9", "solo en 16:9"}},
        {"Improving backdrops", {"Amélioration des décors", "Hintergründe werden verbessert", "Miglioramento sfondi in corso", "Mejorando los fondos"}},
        {"Backdrops not improved", {"Décors non améliorés", "Hintergründe nicht verbessert", "Sfondi non migliorati", "Fondos sin mejorar"}},
        {"The upscaling tool is missing", {"Outil d'agrandissement introuvable", "Vergrößerungsprogramm fehlt", "Manca lo strumento di miglioramento", "Falta la herramienta de mejora"}},
        {"This graphics card may not be supported", {"Carte graphique non compatible ?", "Grafikkarte evtl. nicht unterstützt", "La scheda video potrebbe non essere compatibile", "La tarjeta gráfica quizá no es compatible"}},
        {"Download Real-ESRGAN?", {"Télécharger Real-ESRGAN ?", "Real-ESRGAN herunterladen?", "Scaricare Real-ESRGAN?", "¿Descargar Real-ESRGAN?"}},
        {"45 MB from the official page github.com/xinntao", {"45 Mo de la page officielle github.com/xinntao", "45 MB von der offiziellen Seite github.com/xinntao", "45 MB dalla pagina ufficiale github.com/xinntao", "45 MB de la página oficial github.com/xinntao"}},
        {"Cross: download      Esc: cancel", {"Croix : télécharger      Échap : annuler", "Kreuz: laden      Esc: abbrechen", "Croce: scarica      Esc: annulla", "Cruz: descargar      Esc: cancelar"}},
        {"Downloading Real-ESRGAN", {"Téléchargement de Real-ESRGAN", "Real-ESRGAN wird geladen", "Scarico Real-ESRGAN", "Descargando Real-ESRGAN"}},
        {"Download failed: check the connection", {"Échec : vérifiez la connexion", "Fehlgeschlagen: Verbindung prüfen", "Scaricamento non riuscito: controlla la rete", "Descarga fallida: revisa la conexión"}},
        {"Esc cancels", {"Échap : annuler", "Esc: abbrechen", "Esc / triangolo: annulla", "Esc: cancelar"}},
        {"Esc closes", {"Échap : fermer", "Esc: schließen", "Esc / triangolo: chiudi", "Esc: cerrar"}},
        {"Debug", {"Débogage", "Debug", "Debug", "Depuración"}},
        {"Backdrops (Ctrl+B)", {"Décors (Ctrl+B)", "Hintergründe (Strg+B)", "Sfondi (Ctrl+B)", "Fondos (Ctrl+B)"}},
        {"F12 close", {"F12 fermer", "F12 schließen", "F12 chiude", "F12 cerrar"}},
        {"General", {"Général", "Allgemein", "Generale", "General"}},
        {"Rendering", {"Rendu", "Darstellung", "Rendering", "Renderizado"}},
        {"Original", {"D'origine", "Original", "Originale", "Original"}},
        {"Enhanced", {"Amélioré", "Verbessert", "Migliorato", "Mejorado"}},
        {"Video", {"Vidéo", "Grafik", "Video", "Vídeo"}},
        {"Sound", {"Son", "Ton", "Suono", "Sonido"}},
        {"Game", {"Jeu", "Spiel", "Gioco", "Juego"}},
        {"Controls", {"Commandes", "Steuerung", "Controlli", "Controles"}},
        {"Language", {"Langue", "Sprache", "Lingua", "Idioma"}},
        {"Intro movies", {"Vidéos d'introduction", "Intro-Filme", "Filmati all'avvio", "Vídeos de introducción"}},
        {"Quit game", {"Quitter le jeu", "Spiel beenden", "Esci dal gioco", "Salir del juego"}},
        {"Press again to quit",
         {"Appuyez encore pour quitter", "Zum Beenden nochmal drücken", "Premi ancora per uscire",
          "Pulsa otra vez para salir"}},
        {"Ready", {"Prêt !", "Bereit!", "Pronto!", "¡Listo!"}},
        {"Full screen", {"Plein écran", "Vollbild", "Schermo intero", "Pantalla completa"}},
        {"Vertical sync", {"Synchro verticale", "Vertikale Synchr.", "Sincronia verticale", "Sincronización vertical"}},
        {"Aspect ratio", {"Format", "Bildformat", "Formato", "Formato"}},
        {"Music", {"Musique", "Musik", "Musica", "Música"}},
        {"Effects", {"Effets", "Effekte", "Effetti", "Efectos"}},
        {"Muted", {"Muet", "Stumm", "Muto", "Silencio"}},
        {"Difficulty", {"Difficulté", "Schwierigkeit", "Difficoltà", "Dificultad"}},
        {"Animation speed", {"Vitesse des animations", "Animationstempo", "Velocità animazioni", "Velocidad de animación"}},
        {"Normal", {"Normale", "Normal", "Normale", "Normal"}},
        {"Fast", {"Rapide", "Schnell", "Veloce", "Rápida"}},
        {"Very fast", {"Très rapide", "Sehr schnell", "Molto veloce", "Muy rápida"}},
        {"Move hint", {"Indice de coup", "Zugtipp", "Suggerimento mossa", "Pista de jugada"}},
        {"No", {"Non", "Nein", "No", "No"}},
        {"After 5 seconds", {"Après 5 secondes", "Nach 5 Sekunden", "Dopo 5 secondi", "Tras 5 segundos"}},
        {"After 10 seconds", {"Après 10 secondes", "Nach 10 Sekunden", "Dopo 10 secondi", "Tras 10 segundos"}},
        {"Dialogue text", {"Texte des dialogues", "Dialogtext", "Testo dei dialoghi", "Texto de los diálogos"}},
        {"Letter by letter", {"Lettre par lettre", "Buchstabenweise", "Lettera per lettera", "Letra a letra"}},
        {"Instant", {"Immédiat", "Sofort", "Subito", "Inmediato"}},
        {"Show tutorial", {"Afficher le tutoriel", "Tutorial anzeigen", "Mostra il tutorial", "Mostrar tutorial"}},
        {"Yes", {"Oui", "Ja", "Sì", "Sí"}},
        {"Vibration", {"Vibration", "Vibration", "Vibrazione", "Vibración"}},
        {"Up", {"Haut", "Oben", "Su", "Arriba"}},
        {"Down", {"Bas", "Unten", "Giù", "Abajo"}},
        {"Left", {"Gauche", "Links", "Sinistra", "Izquierda"}},
        {"Right", {"Droite", "Rechts", "Destra", "Derecha"}},
        {"Cross", {"Croix", "Kreuz", "Croce", "Cruz"}},
        {"Triangle (back)", {"Triangle (retour)", "Dreieck (zurück)", "Triangolo (indietro)", "Triángulo (atrás)"}},
        {"Square", {"Carré", "Quadrat", "Quadrato", "Cuadrado"}},
        {"Circle (more info)", {"Rond (plus d'infos)", "Kreis (mehr Infos)", "Cerchio (altre info)", "Círculo (más info)"}},
        {"Start (pause)", {"Start (pause)", "Start (Pause)", "Start (pausa)", "Start (pausa)"}},
        {"Space", {"Espace", "Leertaste", "Spazio", "Espacio"}},
        {"Restore default keys",
         {"Touches par défaut", "Standardtasten", "Ripristina i tasti predefiniti", "Restaurar las teclas"}},
        {"F1 close      L1/R1 change tab",
         {"F1 fermer      L1/R1 changer d'onglet", "F1 schließen      L1/R1 Reiter wechseln",
          "F1 chiude      L1/R1 cambia scheda", "F1 cerrar      L1/R1 cambiar de pestaña"}},
        {"Press the new key for «%»  (Esc cancels)",
         {"Appuyez sur la touche pour «%»  (Échap annule)", "Neue Taste für «%» drücken  (Esc bricht ab)",
          "Premi il nuovo tasto per «%»  (Esc annulla)", "Pulsa la nueva tecla para «%»  (Esc cancela)"}},
        {"Game data not found: use --data with the folder holding pak/ and png/.",
         {"Données du jeu introuvables : indiquez avec --data le dossier contenant pak/ et png/.",
          "Spieldaten nicht gefunden: mit --data den Ordner mit pak/ und png/ angeben.",
          "Dati di gioco non trovati: indicare con --data la cartella con pak/ e png/.",
          "No se encuentran los datos: indica con --data la carpeta con pak/ y png/."}},
    };
    const auto found = Language() ? kTexts.find(key) : kTexts.end();
    return found == kTexts.end() ? key : std::string(found->second[Language() - 1]);
}

}  // namespace wargstone::port
