# Initial D GBA

An unofficial fan port of *Initial D Arcade Stage Ver. 3* for the Game Boy Advance, built by **Bangoo**.

[한국어](README.ko.md) · [Build the game](BUILDING.md) · [Link Battle](#link-battle) · [Controls](#controls) · [Release notes](RELEASES.md)

![35 cars, 9 courses and 31 Legend battles on a moonlit mountain pass](docs/night-pass.svg)

Take the AE86 down Akina at night. Try putting an inside wheel in the gutter through a hairpin, then swap the map for the water cup and see how smoothly you can take the next turn.

The game runs natively on the GBA. Pick one of 35 cars from seven makes, choose a paint color and transmission, and follow a tuning course. Your driver card keeps your upgrades, race results and course records.

**[v0.8.4 hotfix](RELEASES.md#v084-hotfix)** · Headlights now follow the projected edges of the road in both views. Pause a solo run to see the game mode, course and direction. Turn **TELEMETRY** on in the pause menu to keep them visible as you drive.

**[v0.8.4](RELEASES.md#v084-english)** · Chase-view rivals now scale with both the camera angle and their heading. All 35 cars use the new projection. Look for better detail in the roadside trees and smoother transitions where fences follow a wall around a bend.

Night races use a 54° headlight beam in both views. Roadside trees no longer leave dark patches on the lit pavement. In chase view, your rear plate shows the first three characters of your driver name. Enter `BANGO` and you'll see `BAN` on the car.

## Pick a race

| Mode | How to play |
| --- | --- |
| Legend of the Street | Beat rivals to earn points and open new battles. There are 31 matchups across nine courses. |
| Time Attack | Chase your ghost on a timed run. Press **L** at Select Course for Free Run, then use **Up / Down** to practice a single section. |
| Bunta Challenge | Enter with at least 4,000 points. Earn up to 15 stars per course. Once you have 11 stars on Akina, your next race there moves to the snow. |
| Quick Battle | Press **R** at Select Mode to race the gold AE86. |
| Link Battle | [Race another player](#link-battle) over a Link Cable or try automatic matching with two GBA Wireless Adapters. |

Drive both directions on **Myogi, Usui, Akagi, Akina, Irohazaka, Happogahara, Shomaru, Tsuchisaka** and **Akina Snow**. In Time Attack, Happogahara and Akina Snow are night runs.

## Link Battle

Run the same v0.8.4 build on both systems. Choose a driver and reach **Select Mode** on each. Wireless support is experimental. The emulator tests used a simulated adapter. Physical adapters still need testing.

| How to connect | What to do |
| --- | --- |
| Wireless | Fit a GBA Wireless Adapter to each system. Matching starts automatically at **Select Mode**. If one driver is already racing solo with entry enabled, the other can join from **Select Mode**. No room search is needed. |
| Link Cable | Connect the two systems with a GBA Link Cable. Both players press **SELECT** at **Select Mode**, then **A** for **CONNECT**. |
| Cable challenge during a solo run | Before starting solo, open **Link Battle** with **SELECT**, press **L**, choose **ACCEPT CHALLENGERS** and confirm with **A**. Once the driver is racing, the challenger opens **Link Battle** and presses **R** for **CHALLENGE**. |

**Set the race.** Press **SELECT** at **Select Mode** to open **Link Battle**. Use the D-pad to set the course, conditions, **BOOST** and **CONTACT**. Player 1’s settings apply. With wireless, **L** switches automatic entry on or off. A driver already racing solo gets priority as Player 1. Otherwise the longer wait usually gets Player 1. Check your assignment on screen.

**Confirm the match.** At **MATCH FOUND**, check the course and both cars. Each player must press **START** once after the screen appears. If you were holding it, release it first. **A** alone will not confirm. Press **B** to back out. If wireless shows **AUTO OFF**, open **Link Battle** and press **L** to enable entry again.

**Joining a solo run starts a new race.** The challenge uses the running driver’s course and conditions, with **BOOST** and **CONTACT** on. Declining a wireless challenge resumes the solo run. With a cable, the solo run ends when the challenge banner finishes, before both drivers confirm. The unfinished run does not count as a win or loss.

**During and after the race.** Each driver can switch views independently. Either driver can press **START + SELECT** to cancel. After a completed race, both players can press **A** to return to the lobby or press **B** for the title screen. Link Battles are exhibitions and do not update driver records.

## Controls

| During a race | Action |
| --- | --- |
| Left / Right | Steer |
| A / B | Accelerate / brake |
| L / R | Shift down / up in manual. Tap **L** for a temporary downshift in automatic. |
| SELECT | Switch between chase and bumper views |
| START | Pause or resume a solo race with Quick Retire off |

On **Select Car**, press **Left / Right** to change models and **Up / Down** to change paint. Press **L** on **Transmission** or **Saved Data** to see tuning options.

**Hills and water cup** · On **Saved Data**, press **Up** or **Down** to open **Card Options**. Adjust **HILLS** for road elevation and **HILL SPEED** for the effect of slopes in offline rival races. Set **Navigation** to **Water Cup** to replace the map. Press **A** to save.

## Build and play

Follow the [Linux build guide](BUILDING.md) to build locally from this repository and the specified revision of Reimagined. The guide covers setup, verification and troubleshooting. This repository contains the GBA engine and converters. Game assets and a playable ROM are not included.

Compare the SHA-256 of your local `InitialD-GBA-v0.8.4.gba` with the [reference build](RELEASES.md#v084-verification).

The game uses **128 KiB Flash** for five driver profiles. Two recent Time Attack ghosts can carry over between sessions. Back up your save before changing builds. Start from power-on and avoid loading an older emulator save state.

## Credits

- **GBA port** by Bangoo
- Wireless support uses Rodrigo Alfonso’s **gba-link-connection** v8.0.5. [MIT license](wireless/rfu/LICENSE.txt)
- **Special thanks** to Team MUPUNG
- **Very special thanks** to Camilla and Marie Stella
- Thanks to [distilledorion-sketch and the Reimagined contributors](https://github.com/distilledorion-sketch/Initial-D-Arcade-Stage-3-Reimagined) for the PC project used as a reference and build input.

This independent fan project has no affiliation with or endorsement from SEGA, Nintendo or the original rights holders. All original artwork, music and trademarks belong to their respective owners.

For bug reports, include the build, device or emulator, car, course, view and steps to reproduce. Please keep ROMs, saves and extracted game files out of issues and pull requests.
