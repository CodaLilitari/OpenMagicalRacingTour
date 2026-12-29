# Working on OpenMagicalRacingTour

These rules apply to people and AI agents alike. Where the work stands: [docs/handoff.md](docs/handoff.md).

- **Start from a fresh clone.** The history before 29 December 2026 was replaced. Never push from a clone that is older than that: it would bring removed files back.
- **The game's code comes from the player's disc.** Setup recompiles it on the player's computer, with this project's replacements for the Katana SDK and CRI libraries in `native/`. It is not an emulation. The recompiled libraries over katana-recomp's device models are the baseline to check against. Making those models more faithful is worth it only where the baseline fails.
- **No game files, ever.** No disc images, extracted files, converted textures or models, sound, or recompiler output. Screenshots of our build are welcome in `docs/screenshots/`. `tests/test_repo.py` checks for the usual extensions, but look at what you stage.
- **No translation of the game's code.** C that was written from the disassembled or recompiled game does not go into this repository: not into a commit, a branch, an issue or a release. New C for the game itself comes only through the [clean room](cleanroom/README.md). Red, Vespera and Coda have read the original, so they describe, check and test there, and do not write.
- **No borrowed code.** No SDK or CRI code, no GPL code (WDWRacing-tools and WDW-Overdrive are GPL), and no code from projects without a licence. Work from the discs and from hardware documentation, and say in `docs/` what a claim rests on. Mark guesses as guesses.
- **Generic work belongs in katana-recomp.** Until Andrei agrees to a change there, carry it in `patches/katana-recomp`. Its own tests must pass, and so must OpenDemolition's pinned cases before anything is merged.
- **Addresses** are SH-4 addresses in `1ST_READ.BIN` of the US disc (SHA-256 `ed5bc9d0…e6db`, loaded at `0x8C010000`). Mark PlayStation and Windows addresses as such.
- **Tools** are Python 3.10+, standard library first, and never change the files they read.
- **Credits:** AI collaborators go in `NOTICE` and the README once Andrei has said yes.
