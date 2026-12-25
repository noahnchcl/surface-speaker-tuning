# surface-speaker-tuning

Fuller speaker sound for Microsoft Surface devices on Linux. *[Deutsche Anleitung](README.de.md)*

> **Beta.** This is an early test version. So far it has only been used on one device, a Surface Pro 9 (Intel) with Ubuntu 24.04. Expect rough edges, start at low volume, and please open an issue to say whether it works on yours. No warranty of any kind.

On Windows, Surface speakers are not driven directly. An audio driver component (SurfaceAPO) applies an EQ, raises bass and treble at low volume, and limits the ranges the small speakers cannot handle. Linux plays the raw signal, which sounds thin. This project rebuilds that processing as a small PipeWire filter and uses **the tuning made for your exact device**.

The tuning files belong to Microsoft and are **not included**. The installer reads them from the official driver package or from your own Windows partition. You do not need Windows.

## What it does

- **Fuller sound:** lifts the range below roughly 600 Hz (Pro 9) and catches loud passages with a compressor.
- **Good at low volume too:** the quieter you listen, the more bass and treble are raised, so music does not turn thin.
- **Less harsh:** lowers the shrill range around 4 kHz (Pro 9).
- **Protects the speakers:** cuts very deep bass and limits ranges that tend to rattle.
- **Louder where there is headroom:** a volume curve closer to Windows and a loudness boost, with a limiter against clipping.

It only affects the built-in speakers, not headphones or HDMI.

## Supported devices

| Device | Tuning | State |
|---|---|---|
| Surface Pro 9 (Intel) | `1284` | in daily use on Ubuntu 24.04, PipeWire 1.0, WirePlumber 0.4 |
| Tunings `122E`, `1248` (internal name "Catania") | | files are read and pass the offline checks, never tried on a device |

Other models work if their driver package contains `SurfaceAPO_<id>.json` for the built-in Realtek codec. Your id is the last four digits of `cat /sys/class/sound/hwC*D0/subsystem_id`. The installer stops with a message if nothing fits. Reports are welcome.

## Install

```bash
sudo apt install git build-essential python3 7zip pipewire wireplumber
git clone https://github.com/noahnchcl/surface-speaker-tuning.git
cd surface-speaker-tuning
```

1. Download the `.msi` for your model from [Microsoft's list of Surface driver packages](https://learn.microsoft.com/surface/manage-surface-driver-and-firmware-updates) (about 900 MB for the Pro 9).
2. Run `./install.sh ~/Downloads/SurfacePro9_….msi`. With a mounted Windows partition, plain `./install.sh` is enough.
3. Turn the volume down a little and start it:

```bash
surface-sound on       # also starts at every login
surface-sound off
surface-sound status
```

Nothing is installed system-wide and only one small JSON file is taken out of the package. If the command is not found, log out and in once, or use `~/.local/bin/surface-sound`. `./uninstall.sh` removes everything.

## Good to know

- **Switch with `surface-sound off`, not in the sound settings.** While it is on, the raw speaker output runs at 100 % and the filter applies the volume. Selecting the raw output directly would be loud.
- After installing, log out and in once so that the output order takes effect. Bluetooth headphones are meant to keep priority.
- It adds about 20 ms of delay and uses 1 to 3 % of one CPU core on a Pro 9.
- To change the loudness boost (default 6 dB, 0 to 9), edit `Boost dB` in `~/.local/lib/surface-sound/surface-sound.conf`, then turn it off and on.

## How close is it to Windows?

| Stage | |
|---|---|
| Main EQ, volume dependent bass and treble | exact, same filter coefficients |
| Multiband compressor, narrow band limiters, output limiter | same parameters, but the algorithm is my own guess |
| Volume slider curve (about `s^1.75`), 6 dB loudness boost | approximated |

No Microsoft code is used and none was disassembled.

**Use at your own risk.** The limiters are there to protect the speakers, but they are not Microsoft's originals. If something rattles or distorts, turn it down.

## Tests

`python3 tests/test_all.py` needs numpy and scipy, uses a made-up tuning and plays no sound.

## License

[MIT](LICENSE) for everything in this repository. Not affiliated with or endorsed by Microsoft. Surface and Windows are trademarks of Microsoft.
