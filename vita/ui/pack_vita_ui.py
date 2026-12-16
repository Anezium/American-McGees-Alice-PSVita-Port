#!/usr/bin/env python3
"""Package vita/ui/ into a deterministic Quake3/FAKK2 pak9_vita_ui.pk3 archive.

Because FS_AddGameDirectory() pushes pak*.pk3 in alphabetical order onto the head
of fs_searchpaths AFTER the loose base/ directory, mounting pak9_vita_ui.pk3 from
app0:base/pak9_vita_ui.pk3 provides PS Vita controller menus (with PS button icons,
controls diagram, Frame Rate, and Language selector) across INT, FRA, DEU, and ESN
without modifying owner PC assets or conflicting with localized art/dub/font packs.
"""
import argparse
import pathlib
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent
INCLUDE_DIRS = ("INT", "scripts", "ui")

# Authentic Latin-1 translations for PS Vita URC labels in FRA / DEU / ESN.
# Only exact title/shader lines are substituted so widget layout stays identical.
URC_TRANSLATIONS: dict[str, dict[str, str]] = {
    "FRA": {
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
        'title\t\t\t"Inventory"': 'title\t\t\t"Inventaire"',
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
        'title\t\t\t"Quitting will cause you to"': 'title\t\t\t"Quitter entraînera la perte"',
        'title\t\t\t"lose any unsaved progress."': 'title\t\t\t"des progrès non sauvegardés."',
        'title\t\t\t"Yes"': 'title\t\t\t"Oui"',
        'title\t\t\t"No"': 'title\t\t\t"Non"',
        'title\t\t\t"Credits"': 'title\t\t\t"Crédits"',
    },
    "DEU": {
        'shader INT/audio_video.tga': 'shader ui/control/head_2_audio',
        'title\t\t\t"Press START Button"': 'title\t\t\t"START drücken"',
        'title\t\t\t"Change"': 'title\t\t\t"Ändern"',
        'title\t\t\t"Select"': 'title\t\t\t"Auswählen"',
        'title\t\t\t"Back"': 'title\t\t\t"Zurück"',
        'title\t\t\t"Back to game"': 'title\t\t\t"Zurück zum Spiel"',
        'title\t\t\t"Apply"': 'title\t\t\t"Anwenden"',
        'title\t\t\t"Cancel"': 'title\t\t\t"Abbrechen"',
        'title\t\t\t"Controls"': 'title\t\t\t"Steuerung"',
        'title\t\t\t"Alt Attack"': 'title\t\t\t"Alternativangriff"',
        'title\t\t\t"Cheshire Cat"': 'title\t\t\t"Grinsekatze"',
        'title\t\t\t"Prev / Next Weapon"': 'title\t\t\t"Vorh. / Nächste Waffe"',
        'title\t\t\t"Inventory"': 'title\t\t\t"Inventar"',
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
        'title\t\t\t"Inventory"': 'title\t\t\t"Inventario"',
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
        'title\t\t\t"Quitting will cause you to"': 'title\t\t\t"Si sales perderás todo el"',
        'title\t\t\t"lose any unsaved progress."': 'title\t\t\t"progreso sin guardar."',
        'title\t\t\t"Yes"': 'title\t\t\t"Sí"',
        'title\t\t\t"No"': 'title\t\t\t"No"',
        'title\t\t\t"Credits"': 'title\t\t\t"Créditos"',
    },
}


def translate_urc(raw_bytes: bytes, lang: str) -> bytes:
    text = raw_bytes.decode("latin-1")
    mapping = URC_TRANSLATIONS[lang]
    for src, dst in mapping.items():
        text = text.replace(src, dst)
    return text.encode("latin-1")


def pack(out_path: pathlib.Path) -> list[str]:
    entries: list[tuple[str, bytes]] = []
    for sub in INCLUDE_DIRS:
        base = ROOT / sub
        if not base.exists():
            continue
        for p in sorted(base.rglob("*")):
            if p.is_file():
                arcname = p.relative_to(ROOT).as_posix()
                entries.append((arcname, p.read_bytes()))

    int_dir = ROOT / "INT"
    if int_dir.exists():
        for lang in ("DEU", "ESN", "FRA"):
            for p in sorted(int_dir.glob("*.urc")):
                arcname = f"{lang}/{p.name}"
                entries.append((arcname, translate_urc(p.read_bytes(), lang)))

    entries.sort(key=lambda item: item[0])
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for arcname, payload in entries:
            zi = zipfile.ZipInfo(arcname, date_time=(2026, 1, 1, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            z.writestr(zi, payload)
    return [a for a, _ in entries]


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
