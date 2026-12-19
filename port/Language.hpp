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
        {"Improved path", {"Chemin amélioré", "Verbesserter Weg", "Percorso migliorato", "Camino mejorado"}},
        {"16:9 dialogues", {"Dialogues 16:9", "Dialoge 16:9", "Dialoghi 16:9", "Diálogos 16:9"}},
        {"Off", {"Non", "Aus", "Off", "No"}},
        {"Original art", {"D'origine", "Originale", "Originali", "Originales"}},
        {"Remastered", {"Remastérisés", "Überarbeitet", "Rimasterizzati", "Remasterizados"}},
        {"16:9 only", {"16:9 seulement", "nur 16:9", "solo in 16:9", "solo en 16:9"}},
        {"Improving backdrops", {"Amélioration des décors", "Hintergründe werden verbessert", "Miglioramento sfondi in corso", "Mejorando los fondos"}},
        {"Backdrops not improved", {"Décors non améliorés", "Hintergründe nicht verbessert", "Sfondi non migliorati", "Fondos sin mejorar"}},
        {"The upscaling tool is missing", {"Outil d'agrandissement introuvable", "Vergrößerungsprogramm fehlt", "Manca lo strumento di miglioramento", "Falta la herramienta de mejora"}},
        {"This graphics card may not be supported", {"Carte graphique non compatible ?", "Grafikkarte evtl. nicht unterstützt", "La scheda video potrebbe non essere compatibile", "La tarjeta gráfica quizá no es compatible"}},
        {"Opening", {"Ouverture", "Öffne", "Apro", "Abriendo"}},
        {"Disc recognised", {"Disque reconnu", "Disc erkannt", "Disco riconosciuto", "Disco reconocido"}},
        {"Files on the disc", {"Fichiers sur le disque", "Dateien auf der Disc", "File sul disco", "Archivos en el disco"}},
        {"Pictures converted", {"Images converties", "Bilder umgewandelt", "Immagini convertite", "Imágenes convertidas"}},
        {"Scripts prepared", {"Scripts préparés", "Skripte vorbereitet", "Script preparati", "Scripts preparados"}},
        {"The file cannot be opened", {"Impossible d'ouvrir le fichier", "Die Datei lässt sich nicht öffnen", "Impossibile aprire il file", "No se puede abrir el archivo"}},
        {"This CHD file cannot be read", {"Fichier CHD illisible", "CHD-Datei nicht lesbar", "Impossibile leggere questo file CHD", "No se puede leer este CHD"}},
        {"This is not a disc image", {"Ce n'est pas une image disque", "Kein Disc-Abbild", "Non è un'immagine disco", "No es una imagen de disco"}},
        {"The disc image is damaged", {"Image disque endommagée", "Disc-Abbild beschädigt", "L'immagine del disco è rovinata", "La imagen está dañada"}},
        {"This is not the European version (SLES-54995)", {"Ce n'est pas la version européenne (SLES-54995)", "Nicht die europäische Version (SLES-54995)", "Non è la versione europea (SLES-54995)", "No es la versión europea (SLES-54995)"}},
        {"Cannot write: is the drive full?", {"Écriture impossible : disque plein ?", "Schreiben nicht möglich: Datenträger voll?", "Impossibile scrivere: il disco è pieno?", "No se puede escribir: ¿disco lleno?"}},
        {"Installation cancelled", {"Installation annulée", "Installation abgebrochen", "Installazione annullata", "Instalación cancelada"}},
        {"Drop your disc image here (.chd or .iso)", {"Déposez votre image disque ici (.chd ou .iso)", "Disc-Abbild hierher ziehen (.chd oder .iso)", "Trascina qui la tua immagine del disco (.chd o .iso)", "Arrastra aquí tu imagen de disco (.chd o .iso)"}},
        {"or click to choose the file", {"ou cliquez pour choisir le fichier", "oder klicken, um die Datei zu wählen", "oppure fai clic per cercare il file", "o haz clic para elegir el archivo"}},
        {"Puzzle Quest: Challenge of the Warlords - PS2, European version (SLES-54995)",
         {"Puzzle Quest: Challenge of the Warlords - PS2, version européenne (SLES-54995)",
          "Puzzle Quest: Challenge of the Warlords - PS2, europäische Version (SLES-54995)",
          "Puzzle Quest: Challenge of the Warlords - PS2, versione europea (SLES-54995)",
          "Puzzle Quest: Challenge of the Warlords - PS2, versión europea (SLES-54995)"}},
        {"PS2 disc image (.chd, .iso)",
         {"Image disque PS2 (.chd, .iso)",
          "PS2-Disc-Abbild (.chd, .iso)",
          "Immagine disco PS2 (.chd, .iso)",
          "Imagen de disco PS2 (.chd, .iso)"}},
        {"Wargstone is an amateur project, made to preserve the original PS2 version of the game. It is not affiliated with, endorsed or supported in any way by Infinite Interactive, D3Publisher, Sony Interactive Entertainment or any other rights holder; names, trademarks and game content belong to their owners. No game data is included: to use it you need a dump of your own original disc.",
         {"Wargstone est un projet amateur, destiné à préserver la version originale PS2 du jeu. Il n'est ni affilié, ni approuvé, ni soutenu de quelque manière que ce soit par Infinite Interactive, D3Publisher, Sony Interactive Entertainment ou tout autre ayant droit ; les noms, marques et contenus du jeu appartiennent à leurs propriétaires. Aucune donnée du jeu n'est fournie : son utilisation nécessite une copie (dump) de votre propre disque original.",
          "Wargstone ist ein Hobbyprojekt zur Bewahrung der ursprünglichen PS2-Version des Spiels. Es steht in keiner Verbindung zu Infinite Interactive, D3Publisher, Sony Interactive Entertainment oder anderen Rechteinhabern und wird von ihnen weder gebilligt noch unterstützt; Namen, Marken und Spielinhalte gehören ihren jeweiligen Eigentümern. Spieldaten sind nicht enthalten: Zur Nutzung ist ein Abbild (Dump) der eigenen Original-Disc erforderlich.",
          "Wargstone è un progetto amatoriale, nato per preservare la versione originale PS2 del gioco. Non è affiliato, approvato né supportato in alcun modo da Infinite Interactive, D3Publisher, Sony Interactive Entertainment o altri titolari dei diritti; nomi, marchi e contenuti del gioco appartengono ai rispettivi proprietari. Non contiene dati del gioco: per usarlo serve il dump del proprio disco originale.",
          "Wargstone es un proyecto de aficionado, creado para preservar la versión original de PS2 del juego. No está afiliado, aprobado ni respaldado en modo alguno por Infinite Interactive, D3Publisher, Sony Interactive Entertainment ni ningún otro titular de derechos; los nombres, marcas y contenidos del juego pertenecen a sus propietarios. No incluye datos del juego: para usarlo necesitas un volcado (dump) de tu propio disco original."}},
        {"Installation complete", {"Installation terminée", "Installation abgeschlossen", "Installazione completata", "Instalación completada"}},
        {"Click the box to choose another file", {"Cliquez sur le cadre pour choisir un autre fichier", "Auf den Kasten klicken, um eine andere Datei zu wählen", "Fai clic sul riquadro per scegliere un altro file", "Haz clic en el recuadro para elegir otro archivo"}},
        {"Play", {"Jouer", "Spielen", "Gioca", "Jugar"}},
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
