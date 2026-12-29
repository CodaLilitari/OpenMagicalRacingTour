# Optional updates and upgrades

Open **Updates** in Setup. Automatic checks start **off**. The update preference belongs to that copy of Setup. A newly unpacked release starts offline as well.

![Update settings with automatic checks off](screenshots/setup-updates.png)

| Choice | When you open Setup |
| --- | --- |
| Off | No update request. Use **Check now** to ask once. |
| Check only | Check for a newer stable version. Review the version and size, then choose **Get update** to download it. |
| Download automatically | Check, download and verify a newer release, and extract it into a separate folder. Use **Open new Setup** when ready. |

The updater runs only from Setup. Direct play, the game executable and the command-line pack builders never check for releases. There is no scheduled task or background service. Closing the game does not start an upgrade.

## Reuse a player

The next Setup can reuse the original data in an installed player. Keep the current installation intact and back up your saves first. Finish any race and close the previous game before copying cards.

1. Choose **Open new Setup**. If the previous installation has extracted tracks, Setup offers its `tracks/disc.toc`. You can also choose this file manually when upgrading from v0.1.0. Choose the file inside the previous player's **tracks** folder. For direct-read installations, supply the original GDI or CHD again.
2. Pick a **new** player folder outside the old one. Setup checks all 19 original tracks, then copies and verifies them in the new folder. Keep about 4 GiB free. The source launcher requires **Read disc directly** to be off for this operation.
3. **Copy cards** is off unless you turn it on. When selected, Setup copies the previous player's 128 KiB VMU cards from `saves` (A1 through D2) into the new player. It checks each copy and never replaces a card. Quick states, settings and loose files stay with the old version. Load progress using the game's own save menu.
4. Choose the artwork and settings you want. Provide the UK ISO again for PC audio and artwork, or `LEVEL.PKR` for artwork alone. Build any local Restored bank separately. Setup rebuilds the player from verified originals.
5. Keep the previous folders until you have tested the new player and your progress. You can still play the old version directly.

![Previous player's tracks selected, with Copy cards off](screenshots/setup-upgrade.png)

An extraction by v0.2.0 or newer also contains a portable `tracks/installed.gdi`. Use this as an ordinary GDI input when you want to read the disc files independently. Choose `disc.toc` for an upgrade with card transfer.

```sh
python3 -B tools/setup_player.py /games/old/tracks/disc.toc /games/new --cc gcc --hd-packs --copy-cards
```

## What gets downloaded

[The updater](../tools/updates.py) reads the [latest published release](https://docs.github.com/en/rest/releases/releases#get-the-latest-release) for `CodaLilitari/OpenMagicalRacingTour` over HTTPS. It selects the matching Windows Full or source ZIP and requires its exact release URL, size and [SHA-256 digest](https://docs.github.com/en/rest/releases/assets#get-a-release-asset). It ignores draft, preview, older and current versions. It never requests an account token or uploads game files, save data or local paths.

The ZIP must have the expected layout. The updater rejects unexpected download hosts, duplicate paths, links, out-of-folder entries, incorrect hashes and incomplete bundles. It checks the staged files again before opening. These checks depend on GitHub's release and digest coming from the same trusted account. There is no independent code-signing certificate. To check a download yourself, follow [the release guide](release.md).

The preference is kept in `omrt-updates.json` and the staged file receipt in `omrt-staged-windows.json` or `omrt-staged-source.json` beside Setup. A source checkout keeps this state one level above Git. If connectivity, permissions, disk space or verification fails, the current installation remains usable. If a target directory already exists and cannot be verified, leave it intact and open a fresh release in another folder.
