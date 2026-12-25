# surface-speaker-tuning

Vollerer Lautsprecherklang für Microsoft-Surface-Geräte unter Linux. *[English](README.md)*

> **Testphase.** Das ist eine frühe Testversion. Bisher läuft sie nur auf einem einzigen Gerät, einem Surface Pro 9 (Intel) mit Ubuntu 24.04. Fang mit geringer Lautstärke an und schreib gern ein Issue, ob es bei dir klappt. Ohne jede Gewähr.

Unter Windows bearbeitet ein Treiber (SurfaceAPO) den Ton, bevor er zu den Lautsprechern geht: Er gleicht den Klang aus, hebt bei leiser Wiedergabe Bässe und Höhen an und begrenzt, was die kleinen Lautsprecher nicht schaffen. Linux spielt den Ton unbearbeitet ab, deshalb klingt es dünn. Dieses Projekt baut die Bearbeitung als kleinen PipeWire-Filter nach und nutzt **die Abstimmung für genau dein Gerät**.

Die Abstimmungsdateien gehören Microsoft und sind **nicht enthalten**. Der Installer liest sie aus dem offiziellen Treiberpaket oder aus deiner Windows-Partition. Windows brauchst du dafür nicht.

## Was es bewirkt

- **Vollerer Klang:** hebt den Bereich unter etwa 600 Hz an (Pro 9) und fängt laute Stellen mit einem Kompressor ab.
- **Auch leise gut:** Je leiser du hörst, desto stärker werden Bässe und Höhen angehoben.
- **Weniger schrill:** senkt den Bereich um 4 kHz ab (Pro 9).
- **Schutz für die Lautsprecher:** begrenzt sehr tiefe Töne und Bereiche, die leicht scheppern.
- **Lauter, wo noch Luft ist:** Lautstärkekurve ähnlich wie unter Windows, dazu eine Anhebung mit Begrenzer gegen Übersteuern.

Es wirkt nur auf die eingebauten Lautsprecher, nicht auf Kopfhörer oder HDMI.

## Einrichten

```bash
sudo apt install git build-essential python3 7zip pipewire wireplumber
git clone https://github.com/noahnchcl/surface-speaker-tuning.git
cd surface-speaker-tuning
```

1. Lade die `.msi` für dein Modell aus [Microsofts Liste der Surface-Treiberpakete](https://learn.microsoft.com/surface/manage-surface-driver-and-firmware-updates) (beim Pro 9 etwa 900 MB).
2. Starte `./install.sh ~/Downloads/SurfacePro9_….msi`. Ist eine Windows-Partition eingehängt, reicht `./install.sh`.
3. Stell die Lautstärke etwas leiser und schalte es ein: `surface-sound on`. Ausschalten geht mit `surface-sound off`, entfernen mit `./uninstall.sh`.

**Schalte immer mit `surface-sound off` um, nicht in den Ton-Einstellungen.** Solange der Filter läuft, steht der normale Lautsprecher-Ausgang auf 100 %, das wäre laut.

Melde dich nach dem Einrichten einmal ab und wieder an. Getestet ist bisher nur das Surface Pro 9 (Intel) mit Ubuntu 24.04. Die Klangfilter sind exakt übernommen, Kompressor und Begrenzer nachempfunden. **Benutzung auf eigene Gefahr.** Alles Weitere steht in der [englischen Anleitung](README.md).
