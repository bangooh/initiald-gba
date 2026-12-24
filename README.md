# Initial D GBA Tour

An unofficial fan port of *Initial D Arcade Stage Ver. 3* for the Game Boy Advance, built by **Bangoo**.

[한국어](README.ko.md) · [Build the game](BUILDING.md) · [Controls](#controls) · [Release notes](RELEASES.md)

![35 cars, 9 courses and 31 Legend battles on a moonlit mountain pass](docs/night-pass.svg)

Take the AE86 down Akina at night. Try putting an inside wheel in the gutter through a hairpin, then swap the map for the water cup and see how smoothly you can take the next turn.

The game runs natively on the GBA. Pick one of 35 cars from seven makes, choose a paint color and transmission, and follow a tuning course. Your driver card keeps your upgrades, race results and course records.

**Audio and rival car update** · Music, engines and effects now play in VBA Next 1.0.2. Rival cars keep their proportions when you steer past them. If you built the game earlier, back up your save and rebuild with the updated [desktop builder](builder/README.md) or [source](BUILDING.md). The title still reads `v 0.8.0`.

Night races use a 54° headlight beam in both views. Roadside trees no longer leave dark patches on the lit pavement. In chase view, your rear plate shows the first three characters of your driver name. Enter `BANGO` and you'll see `BAN` on the car.

## Pick a race

| Mode | How to play |
| --- | --- |
| Legend of the Street | Beat rivals to earn points and open new battles. There are 31 matchups across nine courses. |
| Time Attack | Chase your ghost on a timed run. Press **L** at Select Course for Free Run, then use **Up / Down** to practice a single section. |
| Bunta Challenge | Enter with at least 4,000 points. Earn up to 15 stars per course. Once you have 11 stars on Akina, your next race there moves to the snow. |
| Quick Battle | Press **R** at Select Mode to race the gold AE86. |
| Link Battle | Press **SELECT** at Select Mode for a two-player race over a GBA Link Cable. Player 1 sets the course and conditions. |

Drive both directions on **Myogi, Usui, Akagi, Akina, Irohazaka, Happogahara, Shomaru, Tsuchisaka** and **Akina Snow**. In Time Attack, Happogahara and Akina Snow are night runs.

## Controls

| During a race | Action |
| --- | --- |
| Left / Right | Steer |
| A / B | Accelerate / brake |
| L / R | Shift down / up in manual. Tap **L** for a temporary downshift in automatic. |
| SELECT | Switch between chase and bumper views |
| START | Pause or resume a solo race with Quick Retire off |

On **Select Car**, press **Left / Right** to change models and **Up / Down** to change paint. Press **L** on **Transmission** or **Saved Data** to see tuning options.

**Water cup** · On **Saved Data**, press **Up** or **Down** to open **Card Options**. Set **Navigation** to **Water Cup** and press **A** to save.

## Build and play

Follow the [Linux build guide](BUILDING.md) to build locally from this repository and the specified revision of Reimagined. The guide covers setup, verification and troubleshooting. This repository contains the GBA engine and converters. Game assets and a playable ROM are not included.

The game uses **128 KiB Flash** for five driver profiles. Two recent Time Attack ghosts can carry over between sessions. Back up your save before changing builds.

## Credits

- **GBA port** by Bangoo
- **Special thanks** to Team MUPUNG
- **Very special thanks** to Camilla and Marie Stella
- Thanks to [distilledorion-sketch and the Reimagined contributors](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined) for the PC project used as a reference and build input.

This independent fan project has no affiliation with or endorsement from SEGA, Nintendo or the original rights holders. All original artwork, music and trademarks belong to their respective owners.

For bug reports, include the build, device or emulator, car, course, view and steps to reproduce. Please keep ROMs, saves and extracted game files out of issues and pull requests.
