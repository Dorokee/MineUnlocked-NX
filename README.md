# Mine Unlocked

Standalone homebrew app for **Minecraft Bedrock 1.26.71** on Switch 1 (Atmosphère),
by **RT Forge**. It enables/disables Vibrant Visuals, exposes the individual
Vibrant Visuals settings so you can tune performance, and controls render distance.

No overlay and no dependency on BetterBedrock NX. All app files use separate paths.

## Controls

Launch `switch/MineUnlocked.nro` from hbmenu.

- D-Pad Up/Down: select / scroll through settings
- D-Pad Left/Right: change the value
- A: toggle Vibrant Visuals / cycle value
- Touch: tap the arrows or the VV toggle
- +: exit

Settings:

1. **Vibrant Visuals** — on/off. On writes the IPS32 exefs patch and the three
   LayeredFS JSON files; off removes them.
2. **Render distance cap** — 16 / 24 / 32 / 36 chunks (sets `render_distance_levels`).
3. **Default render distance** — starting VV render distance, chosen from the cap levels.
4. **Bloom** — On / Off.
5. **Cloud range** — Low / Medium / High / Ultra.
6. **Block light quality** — Low / Medium / High / Ultra (Low/Medium keep point lights off).
7. **Reflections** — Off / Low / Medium / High / Ultra.
8. **Shadow quality** — Low / Medium / High / Ultra (uses the four shadow quality tables).
9. **Volumetric fog** — Off / Low / Medium / High / Ultra.
10. **Upscaling mode** — Bilinear / TAAU.
11. **Handheld resolution** — 360p / 480p / 540p / 720p / 1080p / 1440p / 2160p.
12. **Docked resolution** — 360p / 480p / 540p / 720p / 1080p / 1440p / 2160p.
13. **Mixed-res lighting** — On / Off.

Changes are saved immediately on the SD card. **Restart Minecraft** after changing
settings.

## Installed paths

- `/switch/MineUnlocked.nro` — the app
- `/config/mine-unlocked/config.ini` — app settings
- `/atmosphere/exefs_patches/mine-unlocked-vv/E8A43FBBD4339FB0BB246D8B1D3A583E1114D83A.ips` — VV patch
- `/atmosphere/contents/0100D71004694000/romfs/renderer/platform_config/switch/`
  - `platform_configuration.switch.json`
  - `shadow_configuration.switch.json`
  - `render_distance_configuration.switch.json`

The app only deletes its own generated JSON content when toggling off; stock game
files and other mods' files are not touched. Existing `profile=Fast/Balanced/Quality`
config files are upgraded automatically to the individual settings.

## Notes

- The VV patch was ported manually from the known 1.26.44 offsets to the 1.26.71
  main NSO build `E8A43FBBD4339FB0BB246D8B1D3A583E1114D83A`.
- Saved graphics mode values above 2 (Ray Traced, e.g. left behind by an older
  patch) are clamped to Vibrant Visuals (2), and the Ray Traced path is disabled,
  so Video Settings and gameplay use Vibrant Visuals instead of Ray Traced.
- Block lights, reflections and volumetric fog levels are selected in
  `platform_configuration.switch.json` and use Minecraft's own Switch quality tables
  (`block_light_configuration`, `reflection_configuration`, `volumetric_fog_configuration`);
  shadows use the app's four lighter Switch 1 quality tables.
- Tested build/install, file generation/removal, legacy config upgrade, and IPS
  record validation locally; in-game result still needs a real Minecraft launch to confirm on hardware.
