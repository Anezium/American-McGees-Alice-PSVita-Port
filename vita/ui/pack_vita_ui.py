#!/usr/bin/env python3
"""Package vita/ui/ into a deterministic Quake3/FAKK2 pak9_vita_ui.pk3 archive.

Because FS_AddGameDirectory() pushes pak*.pk3 in alphabetical order onto the head
of fs_searchpaths AFTER the loose base/ directory, mounting pak9_vita_ui.pk3 from
app0:base/pak9_vita_ui.pk3 provides PS Vita controller menus (with PS button icons,
controls diagram, Frame Rate, and Language selector) across INT, FRA, DEU, and ESN
without modifying owner PC assets or conflicting with localized art/dub/font packs.
"""
import argparse
import io
import pathlib
import re
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent
VITA_ROOT = ROOT.parent
BUNDLED_ITALIAN_ROOT = VITA_ROOT / "loc" / "pak5_italiano"
BUNDLED_ITALIAN_DIR = BUNDLED_ITALIAN_ROOT / "dialog"
BUNDLED_ITALIAN_MANIFEST = BUNDLED_ITALIAN_ROOT / "manifest.txt"
BUNDLED_ITALIAN_ARCNAME = "vita_bundled/pak5_italiano.pk3"
BUNDLED_ITALIAN_TLK_COUNT = 43
INCLUDE_DIRS = ("INT", "scripts", "ui")

# Authentic Latin-1 translations for PS Vita URC labels in FRA / DEU / ESN.
# Only exact title/shader lines are substituted so widget layout stays identical.
URC_TRANSLATIONS: dict[str, dict[str, str]] = {
    "FRA": {
        'title\t\t\t"Check for Updates"': 'title\t\t\t"Mises à jour auto"',
        'title\t\t\t"Levels"': 'title\t\t\t"Niveaux"',
        'shader INT/audio_video.tga': 'shader ui/control/head_2_audio',
        'title\t\t\t"Press START Button"': 'title\t\t\t"Appuyez sur START"',
        'title\t\t\t"Change"': 'title\t\t\t"Changer"',
        'title\t\t\t"Select"': 'title\t\t\t"Valider"',
        'title\t\t\t"Back"': 'title\t\t\t"Retour"',
        'title\t\t\t"Back to game"': 'title\t\t\t"Retour au jeu"',
        'title\t\t\t"Apply"': 'title\t\t\t"Appliquer"',
        'title\t\t\t"Cancel"': 'title\t\t\t"Annuler"',
        'title\t\t\t"Controls"': 'title\t\t\t"Commandes"',
        'title\t\t\t"Alt Attack"': 'title\t\t\t"Attaque alt."',
        'title\t\t\t"Cheshire Cat"': 'title\t\t\t"Chat du Cheshire"',
        'title\t\t\t"Prev / Next Weapon"': 'title\t\t\t"Arme préc. / suiv."',
        'title\t\t\t"Vorpal Blade"': 'title\t\t\t"Lame Vorpale"',
        'title\t\t\t"Move / Menu Nav"': 'title\t\t\t"Déplacer / Menu"',
        'title\t\t\t"Primary Attack"': 'title\t\t\t"Attaque principale"',
        'title\t\t\t"Center View / Skip"': 'title\t\t\t"Centrer / Passer"',
        'title\t\t\t"Climb / Swim Down"': 'title\t\t\t"Descendre / Plonger"',
        'title\t\t\t"Jump / Swim Up"': 'title\t\t\t"Sauter / Remonter"',
        'title\t\t\t"Use / Interact"': 'title\t\t\t"Utiliser / Interagir"',
        'title\t\t\t"Turn / Aim / Cursor"': 'title\t\t\t"Tourner / Viser"',
        'title\t\t\t"Touchscreen: Menu Cursor"': 'title\t\t\t"Écran tactile : Curseur"',
        'title\t\t\t"Camera View"': 'title\t\t\t"Caméra"',
        'title\t\t\t"Pause / Menu"': 'title\t\t\t"Pause / Menu"',
        'title\t\t\t"Music Volume"': 'title\t\t\t"Volume musique"',
        'title\t\t\t"Effects Volume"': 'title\t\t\t"Volume effets"',
        'title\t\t\t"Brightness"': 'title\t\t\t"Luminosité"',
        'title\t\t\t"Frame Rate"': 'title\t\t\t"Images / sec"',
        'title\t\t\t"Sensitivity"': 'title\t\t\t"Sensibilité"',
        'title\t\t\t"Invert Vertical Look"': 'title\t\t\t"Inverser caméra"',
        'title\t\t\t"Subtitles"': 'title\t\t\t"Sous-titres"',
        'title\t\t\t"Language"': 'title\t\t\t"Langue"',
        'title\t\t\t"Load"': 'title\t\t\t"Charger"',
        'title\t\t\t"Save"': 'title\t\t\t"Sauver"',
        'title\t\t\t"Delete"': 'title\t\t\t"Effacer"',
        'title\t\t\t"Quit"': 'title\t\t\t"Quitter"',
        'title\t\t\t"Quitting will cause you to"': 'title\t\t\t"La progression non"',
        'title\t\t\t"lose any unsaved progress."': 'title\t\t\t"sauvegardée sera perdue."',
        'title\t\t\t"Yes"': 'title\t\t\t"Oui"',
        'title\t\t\t"No"': 'title\t\t\t"Non"',
        'title\t\t\t"Credits"': 'title\t\t\t"Générique"',
    },
    "DEU": {
        'title\t\t\t"Check for Updates"': 'title\t\t\t"Updates prüfen"',
        'title\t\t\t"Levels"': 'title\t\t\t"Level"',
        'shader INT/audio_video.tga': 'shader ui/control/head_2_audio',
        'title\t\t\t"Press START Button"': 'title\t\t\t"START drücken"',
        'title\t\t\t"Change"': 'title\t\t\t"Wechseln"',
        'title\t\t\t"Select"': 'title\t\t\t"Auswählen"',
        'title\t\t\t"Back"': 'title\t\t\t"Zurück"',
        'title\t\t\t"Back to game"': 'title\t\t\t"Zurück zum Spiel"',
        'title\t\t\t"Apply"': 'title\t\t\t"Anwenden"',
        'title\t\t\t"Cancel"': 'title\t\t\t"Abbrechen"',
        'title\t\t\t"Controls"': 'title\t\t\t"Steuerung"',
        'title\t\t\t"Alt Attack"': 'title\t\t\t"Alternativangriff"',
        'title\t\t\t"Cheshire Cat"': 'title\t\t\t"Grinsekatze"',
        'title\t\t\t"Prev / Next Weapon"': 'title\t\t\t"Vorh. / Nächste Waffe"',
        'title\t\t\t"Vorpal Blade"': 'title\t\t\t"Vorpalklinge"',
        'title\t\t\t"Move / Menu Nav"': 'title\t\t\t"Bewegen / Menü"',
        'title\t\t\t"Primary Attack"': 'title\t\t\t"Primärangriff"',
        'title\t\t\t"Center View / Skip"': 'title\t\t\t"Zentrieren / Weiter"',
        'title\t\t\t"Climb / Swim Down"': 'title\t\t\t"Runter / Tauchen"',
        'title\t\t\t"Jump / Swim Up"': 'title\t\t\t"Springen / Hoch"',
        'title\t\t\t"Use / Interact"': 'title\t\t\t"Verwenden"',
        'title\t\t\t"Turn / Aim / Cursor"': 'title\t\t\t"Drehen / Zielen"',
        'title\t\t\t"Touchscreen: Menu Cursor"': 'title\t\t\t"Touchscreen: Menüzeiger"',
        'title\t\t\t"Camera View"': 'title\t\t\t"Kamera"',
        'title\t\t\t"Pause / Menu"': 'title\t\t\t"Pause / Menü"',
        'title\t\t\t"Music Volume"': 'title\t\t\t"Musiklautstärke"',
        'title\t\t\t"Effects Volume"': 'title\t\t\t"Effektlautstärke"',
        'title\t\t\t"Brightness"': 'title\t\t\t"Helligkeit"',
        'title\t\t\t"Frame Rate"': 'title\t\t\t"Bildrate"',
        'title\t\t\t"Sensitivity"': 'title\t\t\t"Empfindlichkeit"',
        'title\t\t\t"Invert Vertical Look"': 'title\t\t\t"Sicht umkehren"',
        'title\t\t\t"Subtitles"': 'title\t\t\t"Untertitel"',
        'title\t\t\t"Language"': 'title\t\t\t"Sprache"',
        'title\t\t\t"Load"': 'title\t\t\t"Laden"',
        'title\t\t\t"Save"': 'title\t\t\t"Speichern"',
        'title\t\t\t"Delete"': 'title\t\t\t"Löschen"',
        'title\t\t\t"Quit"': 'title\t\t\t"Beenden"',
        'title\t\t\t"Quitting will cause you to"': 'title\t\t\t"Nicht gespeicherte"',
        'title\t\t\t"lose any unsaved progress."': 'title\t\t\t"Fortschritte gehen verloren."',
        'title\t\t\t"Yes"': 'title\t\t\t"Ja"',
        'title\t\t\t"No"': 'title\t\t\t"Nein"',
        'title\t\t\t"Credits"': 'title\t\t\t"Mitwirkende"',
    },
    "ESN": {
        'title\t\t\t"Check for Updates"': 'title\t\t\t"Actualizaciones"',
        'title\t\t\t"Levels"': 'title\t\t\t"Niveles"',
        'shader INT/audio_video.tga': 'shader ui/control/head_2_audio',
        'title\t\t\t"Press START Button"': 'title\t\t\t"Pulsa START"',
        'title\t\t\t"Change"': 'title\t\t\t"Cambiar"',
        'title\t\t\t"Select"': 'title\t\t\t"Seleccionar"',
        'title\t\t\t"Back"': 'title\t\t\t"Atrás"',
        'title\t\t\t"Back to game"': 'title\t\t\t"Volver al juego"',
        'title\t\t\t"Apply"': 'title\t\t\t"Aplicar"',
        'title\t\t\t"Cancel"': 'title\t\t\t"Cancelar"',
        'title\t\t\t"Controls"': 'title\t\t\t"Controles"',
        'title\t\t\t"Alt Attack"': 'title\t\t\t"Ataque sec."',
        'title\t\t\t"Cheshire Cat"': 'title\t\t\t"Gato de Cheshire"',
        'title\t\t\t"Prev / Next Weapon"': 'title\t\t\t"Arma ant. / sig."',
        'title\t\t\t"Vorpal Blade"': 'title\t\t\t"Cuchillo Vorpal"',
        'title\t\t\t"Move / Menu Nav"': 'title\t\t\t"Moverse / Menú"',
        'title\t\t\t"Primary Attack"': 'title\t\t\t"Ataque principal"',
        'title\t\t\t"Center View / Skip"': 'title\t\t\t"Centrar / Saltar"',
        'title\t\t\t"Climb / Swim Down"': 'title\t\t\t"Bajar / Bucear"',
        'title\t\t\t"Jump / Swim Up"': 'title\t\t\t"Saltar / Subir"',
        'title\t\t\t"Use / Interact"': 'title\t\t\t"Usar / Interactuar"',
        'title\t\t\t"Turn / Aim / Cursor"': 'title\t\t\t"Girar / Apuntar"',
        'title\t\t\t"Touchscreen: Menu Cursor"': 'title\t\t\t"Pantalla táctil: Cursor"',
        'title\t\t\t"Camera View"': 'title\t\t\t"Cámara"',
        'title\t\t\t"Pause / Menu"': 'title\t\t\t"Pausa / Menú"',
        'title\t\t\t"Music Volume"': 'title\t\t\t"Volumen música"',
        'title\t\t\t"Effects Volume"': 'title\t\t\t"Volumen efectos"',
        'title\t\t\t"Brightness"': 'title\t\t\t"Brillo"',
        'title\t\t\t"Frame Rate"': 'title\t\t\t"Velocidad FPS"',
        'title\t\t\t"Sensitivity"': 'title\t\t\t"Sensibilidad"',
        'title\t\t\t"Invert Vertical Look"': 'title\t\t\t"Invertir cámara"',
        'title\t\t\t"Subtitles"': 'title\t\t\t"Subtítulos"',
        'title\t\t\t"Language"': 'title\t\t\t"Idioma"',
        'title\t\t\t"Load"': 'title\t\t\t"Cargar"',
        'title\t\t\t"Save"': 'title\t\t\t"Guardar"',
        'title\t\t\t"Delete"': 'title\t\t\t"Borrar"',
        'title\t\t\t"Quit"': 'title\t\t\t"Salir"',
        'title\t\t\t"Quitting will cause you to"': 'title\t\t\t"Se perderán todos los"',
        'title\t\t\t"lose any unsaved progress."': 'title\t\t\t"progresos no guardados."',
        'title\t\t\t"Yes"': 'title\t\t\t"Sí"',
        'title\t\t\t"No"': 'title\t\t\t"No"',
        'title\t\t\t"Credits"': 'title\t\t\t"Créditos"',
    },
}

# Per-file exact shader & layout overrides matching the retail 2011 FRA/DEU/ESN URC artwork
# (prevents English glowA..F lightning flashes from doubling over localized main menu art,
# aligns localized hover glows, and sizes plaque buttons cleanly so no text clips).
URC_FILE_FIXES: dict[str, dict[str, list[tuple[str, str]]]] = {
    "main2.urc": {
        "FRA": [
            # Localized lightning flash shaders (base_f/g/s ship mainA/B/D/E_glow, not glowA..F)
            ("shader\t\t\tui/main/glowA", "shader\t\t\tui/main/mainA_glow"),
            ("shader\t\t\tui/main/glowB", "shader\t\t\tui/main/mainB_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 0 128 256\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowC\n}\n", ""),
            ("shader\t\t\tui/main/glowD", "shader\t\t\tui/main/mainD_glow"),
            ("shader\t\t\tui/main/glowE", "shader\t\t\tui/main/mainE_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 256 128 224\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowF\n}\n", ""),
            # Localized candle wick/smoke and button hover rects from retail FRA/main2.urc
            ("rect\t\t\t67 12 256 64", "rect\t\t\t71 13 290 62"),
            ("rect\t\t\t28 80 256 64", "rect\t\t\t48 86 254 57"),
            ("rect\t\t\t61 159 256 64", "rect\t\t\t68 157 255 64"),
            ("rect\t\t\t236 235 128 64", "rect\t\t\t222 244 150 64"),
            ("rect\t\t\t167 149 32 105", "rect\t\t\t167 0 32 251"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t172 148 16 16\n\tfgcolor\t\t\t0.00 0.00 0.00 1.00\n\tbgcolor\t\t\t1.00 1.00 1.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/smokeMask\n}\n", ""),
            ("rect\t\t\t171 247 16 16", "rect\t\t\t145 239 64 64"),
            ("rect\t\t\t335 400 120 35", "rect\t\t\t335 400 140 35"),
        ],
        "DEU": [
            ("shader\t\t\tui/main/glowA", "shader\t\t\tui/main/mainA_glow"),
            ("shader\t\t\tui/main/glowB", "shader\t\t\tui/main/mainB_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 0 128 256\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowC\n}\n", ""),
            ("shader\t\t\tui/main/glowD", "shader\t\t\tui/main/mainD_glow"),
            ("shader\t\t\tui/main/glowE", "shader\t\t\tui/main/mainE_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 256 128 224\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowF\n}\n", ""),
            ("rect\t\t\t67 12 256 64", "rect\t\t\t43 17 256 64"),
            ("rect\t\t\t28 80 256 64", "rect\t\t\t24 93 290 53"),
            ("rect\t\t\t61 159 256 64", "rect\t\t\t74 159 256 64"),
            ("rect\t\t\t236 235 128 64", "rect\t\t\t167 244 256 64"),
            ("rect\t\t\t167 149 32 105", "rect\t\t\t167 0 32 251"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t172 148 16 16\n\tfgcolor\t\t\t0.00 0.00 0.00 1.00\n\tbgcolor\t\t\t1.00 1.00 1.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/smokeMask\n}\n", ""),
            ("rect\t\t\t171 247 16 16", "rect\t\t\t145 239 64 64"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
            ("rect\t\t\t200 400 100 35", "rect\t\t\t200 400 115 35"),
            ("rect\t\t\t335 400 120 35", "rect\t\t\t335 400 160 35"),
        ],
        "ESN": [
            ("shader\t\t\tui/main/glowA", "shader\t\t\tui/main/mainA_glow"),
            ("shader\t\t\tui/main/glowB", "shader\t\t\tui/main/mainB_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 0 128 256\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowC\n}\n", ""),
            ("shader\t\t\tui/main/glowD", "shader\t\t\tui/main/mainD_glow"),
            ("shader\t\t\tui/main/glowE", "shader\t\t\tui/main/mainE_glow"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t512 256 128 224\n\tfgcolor\t\t\t1.00 1.00 1.00 1.00\n\tbgcolor\t\t\t0.00 0.00 0.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/glowF\n}\n", ""),
            ("rect\t\t\t67 12 256 64", "rect\t\t\t74 12 256 64"),
            ("rect\t\t\t28 80 256 64", "rect\t\t\t34 79 317 67"),
            ("rect\t\t\t61 159 256 64", "rect\t\t\t35 159 256 64"),
            ("rect\t\t\t236 235 128 64", "rect\t\t\t157 244 256 64"),
            ("rect\t\t\t167 149 32 105", "rect\t\t\t167 0 32 251"),
            ("resource\nLabel\n{\n\tname\t\t\t\"Default\"\n\trect\t\t\t172 148 16 16\n\tfgcolor\t\t\t0.00 0.00 0.00 1.00\n\tbgcolor\t\t\t1.00 1.00 1.00 0.00\n\tborderstyle\t\t\"NONE\"\n\tshader\t\t\tui/main/smokeMask\n}\n", ""),
            ("rect\t\t\t171 247 16 16", "rect\t\t\t145 239 64 64"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
            ("rect\t\t\t335 400 120 35", "rect\t\t\t335 400 150 35"),
        ],
    },
    "newgame2.urc": {
        "FRA": [
            ("rect\t\t\t205 81 256 64", "rect\t\t\t262 80 128 64"),
            ("rect\t\t\t205 146 256 64", "rect\t\t\t201 154 256 64"),
            ("rect\t\t\t205 212 256 64", "rect\t\t\t205 223 256 64"),
            ("rect\t\t\t205 270 256 64", "rect\t\t\t149 298 356 64"),
        ],
        "DEU": [
            ("rect\t\t\t205 81 256 64", "rect\t\t\t198 78 256 64"),
            ("rect\t\t\t205 146 256 64", "rect\t\t\t198 153 256 64"),
            ("rect\t\t\t205 212 256 64", "rect\t\t\t198 225 256 64"),
            ("rect\t\t\t205 270 256 64", "rect\t\t\t198 298 256 64"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
            ("rect\t\t\t200 400 100 35", "rect\t\t\t200 400 115 35"),
        ],
        "ESN": [
            ("rect\t\t\t205 81 256 64", "rect\t\t\t257 75 128 64"),
            ("rect\t\t\t205 146 256 64", "rect\t\t\t257 145 128 64"),
            ("rect\t\t\t205 212 256 64", "rect\t\t\t257 223 128 64"),
            ("rect\t\t\t205 270 256 64", "rect\t\t\t198 300 256 64"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
        ],
    },
    "quit2.urc": {
        "FRA": [
            ("rect\t\t\t385 215 40 40", "rect\t\t\t394 221 56 28"),
            ("rect\t\t\t470 215 40 40", "rect\t\t\t474 224 46 22"),
            ("rect\t\t\t364 275 154 44", "rect\t\t\t369 270 176 44"),
        ],
        "DEU": [
            ("rect\t\t\t385 215 40 40", "rect\t\t\t384 221 48 24"),
            ("rect\t\t\t470 215 40 40", "rect\t\t\t474 224 46 22"),
            ("rect\t\t\t364 275 154 44", "rect\t\t\t375 272 176 44"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
            ("rect\t\t\t200 400 100 35", "rect\t\t\t200 400 115 35"),
        ],
        "ESN": [
            ("rect\t\t\t385 215 40 40", "rect\t\t\t364 221 64 28"),
            ("rect\t\t\t470 215 40 40", "rect\t\t\t474 224 46 22"),
            ("rect\t\t\t364 275 154 44", "rect\t\t\t368 277 176 44"),
            ("rect\t\t\t50 400 100 35", "rect\t\t\t50 400 130 35"),
        ],
    },
    "controls2.urc": {
        "FRA": [
            # Fit Appliquer / Annuler cleanly inside the plaque pills (matches retail PC FRA scale 0.8 + wider pill)
            ('title\t\t\t"Appliquer"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 100 35',
             'title\t\t\t"Appliquer"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 118 35'),
            ('title\t\t\t"Annuler"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 100 35',
             'title\t\t\t"Annuler"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 112 35'),
            ('groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
            ('groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
        ],
        "DEU": [
            ('title\t\t\t"Auswählen"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 100 35',
             'title\t\t\t"Auswählen"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 130 35'),
            ('title\t\t\t"Anwenden"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 100 35',
             'title\t\t\t"Anwenden"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 118 35'),
            ('title\t\t\t"Abbrechen"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 100 35',
             'title\t\t\t"Abbrechen"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 118 35'),
            ('groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
            ('groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
        ],
        "ESN": [
            ('title\t\t\t"Seleccionar"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 100 35',
             'title\t\t\t"Seleccionar"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 130 35'),
            ('title\t\t\t"Aplicar"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 100 35',
             'title\t\t\t"Aplicar"\n\tname\t\t\t"Default"\n\trect\t\t\t200 400 112 35'),
            ('title\t\t\t"Cancelar"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 100 35',
             'title\t\t\t"Cancelar"\n\tname\t\t\t"Default"\n\trect\t\t\t50 400 112 35'),
            ('groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_audio_video"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
            ('groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t35 8',
             'groupid\t\t\t"group_game"\n\tfont\t\t\t"asrafel"\n\tfontjustify\t\tcenter center\n\tfontpos\t\t\t32 10\n\tfontscale\t\t0.85'),
        ],
    },
    "loadsave2.urc": {
        "DEU": [
            ("rect\t\t\t400 400 100 35", "rect\t\t\t400 400 110 35"),
            ("rect\t\t\t500 400 100 35", "rect\t\t\t512 400 100 35"),
            ("rect\t\t\t505 405 24 24", "rect\t\t\t517 405 24 24"),
        ],
        "ESN": [
            ("rect\t\t\t400 400 100 35", "rect\t\t\t400 400 110 35"),
            ("rect\t\t\t500 400 100 35", "rect\t\t\t512 400 100 35"),
            ("rect\t\t\t505 405 24 24", "rect\t\t\t517 405 24 24"),
        ],
    },
}


def translate_urc(raw_bytes: bytes, lang: str, filename: str) -> bytes:
    text = raw_bytes.decode("latin-1").replace("\r\n", "\n")
    mapping = URC_TRANSLATIONS[lang]
    for src, dst in mapping.items():
        text = text.replace(src, dst)
    for src, dst in URC_FILE_FIXES.get(filename, {}).get(lang, []):
        if src not in text:
            raise ValueError(f"Expected pattern not found in {lang}/{filename}: {src!r}")
        text = text.replace(src, dst)
    return text.encode("latin-1")


LEVEL_TEXT = {
    "INT": (
        "Level Select", "Difficulty", "Easy", "Normal", "Hard", "Nightmare",
        "Village of the Doomed", "Fortress of Doors", "Vale of Tears", "Wonderland Woods",
        "Looking Glass Land", "Behind the Looking Glass", "Land of Fire and Brimstone",
        "Queen of Hearts Land", "Queensland",
        "Launch", "Level", "Difficulty", "Chapter", "Back",
    ),
    "FRA": (
        "Sélection du niveau", "Difficulté", "Facile", "Normal", "Difficile", "Cauchemar",
        "Village des Damnés", "Forteresse des Portes", "Vallée des Larmes", "Bois du Pays des Merveilles",
        "Pays du Miroir", "De l'autre côté du miroir", "Terre de feu et de soufre",
        "Domaine de la Reine de Coeur", "Royaume de la Reine",
        "Jouer", "Niveau", "Difficulté", "Chapitre", "Retour",
    ),
    "DEU": (
        "Levelauswahl", "Schwierigkeit", "Leicht", "Mittel", "Schwer", "Albtraum",
        "Dorf der Verdammten", "Festung der Türen", "Tal der Tränen", "Wälder des Wunderlands",
        "Spiegelland", "Hinter dem Spiegel", "Land aus Feuer und Schwefel",
        "Land der Herzkönigin", "Königinnenreich",
        "Starten", "Level", "Schwierigkeit", "Kapitel", "Zurück",
    ),
    "ESN": (
        "Selección de nivel", "Dificultad", "Fácil", "Normal", "Difícil", "Pesadilla",
        "Aldea de los Condenados", "Fortaleza de las Puertas", "Valle de Lágrimas", "Bosques del País de las Maravillas",
        "País del Espejo", "Al otro lado del espejo", "Tierra de fuego y azufre",
        "Tierra de la Reina de Corazones", "Reino de la Reina",
        "Jugar", "Nivel", "Dificultad", "Capítulo", "Volver",
    ),
}


def level_menu(lang: str) -> bytes:
    title, *labels = LEVEL_TEXT[lang]
    assert len(labels) == 19
    controls = (ROOT / "INT/controls2.urc").read_text(encoding="latin-1")
    tiles = controls.split("// Background\n", 1)[1].split("// bulb", 1)[0]
    assert tiles.count("staticshader") == 6
    strings = "\n".join(f'    leveltext {i} "{text}"' for i, text in enumerate(labels))
    return f'''menu "levelselect" 640 480 NONE 0.0
bgcolor 0 0 0 1
borderstyle NONE
bgfill 0 0 0 1
fullscreen 1
{tiles}
resource
VitaLevelSelect
{{
    name "campaign"
    rect 0 0 640 480
    borderstyle NONE
    bgcolor 0 0 0 0
    font "asrafel"
    forcescissor
    title "{title}"
{strings}
}}
end.
'''.encode("latin-1")


# Glyph advances in virtual pixels from fonts/asrafel.ritualfont.
# Keep the check independent of the player's installed data.
UPDATE_ADVANCES = {
    " ": 3.75, "A": 12, "C": 11, "M": 13.5, "U": 13.75, "a": 7.75, "c": 8.75,
    "d": 9, "e": 8, "f": 7.5, "h": 8.5, "i": 2.5, "j": 7, "k": 7.75, "l": 6,
    "n": 8, "o": 10, "p": 8.5, "r": 8, "s": 6, "t": 7.75, "u": 10.75,
    "z": 7.75, "à": 9.5, "ü": 9.5,
}


def check_update_row(name: str, payload: bytes) -> None:
    text = payload.decode("latin-1")
    row = text.split("// AUTOMATIC UPDATE CHECK\n")[1]
    title = re.search(r'title\s+"([^"]+)"', row)[1]
    label, box = [tuple(map(int, rect.split())) for rect in
                  re.findall(r"rect\s+([\d ]+)", row)]
    width = sum(UPDATE_ADVANCES[c] for c in title)
    x, y, w, h = label
    bx, by, bw, bh = box
    if not (width <= w and 0 <= x and x+w <= bx and bx+bw <= 640 and
            330 <= y == by and y+max(h, bh) <= 400 and h >= 30 and
            re.search(r'linkcvar\s+"vita_update_check"', row)):
        raise ValueError(f"{name}: invalid update row for {title!r}, {width=} {label=} {box=}")
    print(f"{name}: {title} {width:g}/{w} px, 0 overruns")


def build_bundled_italian_pk3() -> bytes:
    if not BUNDLED_ITALIAN_DIR.is_dir():
        raise FileNotFoundError(f"Missing bundled Italian dialog directory: {BUNDLED_ITALIAN_DIR}")
    if not BUNDLED_ITALIAN_MANIFEST.is_file():
        raise FileNotFoundError(f"Missing bundled Italian manifest: {BUNDLED_ITALIAN_MANIFEST}")
    expected = [
        line.strip().lower()
        for line in BUNDLED_ITALIAN_MANIFEST.read_text(encoding="ascii").splitlines()
        if line.strip()
    ]
    if len(expected) != BUNDLED_ITALIAN_TLK_COUNT or len(set(expected)) != BUNDLED_ITALIAN_TLK_COUNT:
        raise ValueError(
            f"Expected {BUNDLED_ITALIAN_TLK_COUNT} unique entries in {BUNDLED_ITALIAN_MANIFEST}, found {len(expected)}"
        )
    tlk_files = sorted(BUNDLED_ITALIAN_DIR.glob("*.tlk"), key=lambda p: p.name.lower())
    actual = [p.name.lower() for p in tlk_files]
    if actual != sorted(expected):
        raise ValueError(
            f"Italian .tlk directory mismatch against manifest: "
            f"missing={sorted(set(expected) - set(actual))}, extra={sorted(set(actual) - set(expected))}"
        )
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as inner:
        for p in tlk_files:
            payload = p.read_bytes()
            if not payload:
                raise ValueError(f"Empty Italian .tlk file: {p}")
            zi = zipfile.ZipInfo(f"dialog/{p.name.lower()}", date_time=(2026, 1, 1, 0, 0, 0))
            zi.create_system = 3
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            inner.writestr(zi, payload, compress_type=zipfile.ZIP_DEFLATED)
    return buf.getvalue()


def pack(out_path: pathlib.Path) -> list[str]:
    entries: list[tuple[str, bytes, int]] = []
    for sub in INCLUDE_DIRS:
        base = ROOT / sub
        if not base.exists():
            continue
        for p in sorted(base.rglob("*")):
            if p.is_file():
                arcname = p.relative_to(ROOT).as_posix()
                entries.append((arcname, p.read_bytes(), zipfile.ZIP_DEFLATED))

    int_dir = ROOT / "INT"
    if int_dir.exists():
        for lang in ("DEU", "ESN", "FRA"):
            for p in sorted(int_dir.glob("*.urc")):
                arcname = f"{lang}/{p.name}"
                entries.append((arcname, translate_urc(p.read_bytes(), lang, p.name), zipfile.ZIP_DEFLATED))

    for lang in LEVEL_TEXT:
        entries.append((f"{lang}/levelselect2.urc", level_menu(lang), zipfile.ZIP_DEFLATED))

    entries.append((BUNDLED_ITALIAN_ARCNAME, build_bundled_italian_pk3(), zipfile.ZIP_STORED))
    entries.sort(key=lambda item: item[0])
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for arcname, payload, method in entries:
            if arcname.endswith("/controls2.urc"):
                check_update_row(arcname, payload)
            zi = zipfile.ZipInfo(arcname, date_time=(2026, 1, 1, 0, 0, 0))
            zi.create_system = 3
            zi.compress_type = method
            zi.external_attr = 0o644 << 16
            z.writestr(zi, payload, compress_type=method)
    return [a for a, _, _ in entries]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-o",
        "--output",
        type=pathlib.Path,
        default=ROOT / "pak9_vita_ui.pk3",
        help="Output .pk3 path (default: vita/ui/pak9_vita_ui.pk3)",
    )
    args = parser.parse_args()
    archived = pack(args.output)
    print(f"Packed {len(archived)} files into {args.output} ({args.output.stat().st_size:,} bytes)")
    for name in archived:
        print(f"  {name}")


if __name__ == "__main__":
    main()
