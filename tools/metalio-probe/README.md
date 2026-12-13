# Metalio probe

A small Python tool I prepared to inspect my Metalio E-Ink 4 Plus before installing OrbitInk. It reads the hardware and backs up the factory firmware; it is not part of the reader firmware.

It has been tested in simulation but **never on a real Metalio**. The first run on the device is also its first hardware test.

## Usage (macOS)

```sh
git clone https://github.com/Springwip/OrbitInk.git
cd OrbitInk/tools/metalio-probe
./metalio-probe --simulation
./metalio-probe
```

The launcher needs Python 3.10+ and installs pinned dependencies, including esptool 5.7.0, into a local virtual environment. The tool itself blocks network access. Prompts and reports are in French.

It checks the ESP32-S31, reads chip and flash information, makes two full flash dumps in the same session and compares their hashes with a chip-side MD5 check. It then examines the partition table and firmware offline. An optional factory boot log and read-only VCOM query help document the original hardware.

Useful options: `--port`, `--sortie DIR`, `--sans-journal`, `--duree-journal 40`, `--analyser DUMP.bin` and `./metalio-probe tests`.

## Backups and privacy

By default, results go to `~/Documents/metalio-probe/`:

- `brut/`: raw flash dumps and device information. Never share.
- `rapports/`: full reports for personal use.
- `partage/`: redacted reports for sharing after review.
- `restauration/`: manual recovery instructions.

Keep the raw dumps in two safe locations outside Git. The tool rejects output inside a repository. Verify the checksums before considering the backup usable.

The tool refuses flash writes, erases, eFuse burning and unknown commands. Only the narrowly scoped volatile register operations needed for reading are allowed. It never runs the restore procedure or attempts to bypass secure download mode, Secure Boot or encryption. Incomplete dumps are marked and must not be used.

## Further reading

- [Sources and checks](docs/sources-et-verifications.md)
- [End-of-life and archiving](docs/fin-de-vie.md)
- [Detailed original procedure](https://github.com/Springwip/OrbitInk/blob/0ff18b60c19b5d8dc694f5247e804cfeb3e85d1d/tools/metalio-probe/README.md)

Once the hardware is inspected and the useful findings are documented, I plan to archive this tool locally.

Built with [esptool and espefuse](https://github.com/espressif/esptool) (GPL-2.0-or-later, installed dependencies) and hardware references from [CloudZao](https://github.com/CloudZao/Metalio-E-INK4-Plus) (MIT). The tool itself uses the [MIT license](LICENSE).
