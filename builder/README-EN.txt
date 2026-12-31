Initial D GBA 0.8.3 | Bangoo
ROM Builder • New bumper-view graphics for all 35 cars

Extract the whole ZIP. Open the program for your system.
Windows 10/11 x64    Windows/InitialDRomBuilder-0.8.3.exe
macOS 12 or newer    macOS/Initial D GBA ROM Builder.app (Apple silicon and Intel)

1. Select your original gds-0033.chd. On Windows, click Browse.
2. Choose a new .gba filename in a writable local folder. On Windows, use Save as.
3. Click Create ROM and wait for verification.

The utility reads the GD image locally and uses it to restore the bundled encrypted fan port.
Keep the macOS app intact. Both platforms include the package. There is no extra file to select.
This process does not extract arcade files or compile the game from source. It requires no network,
never replaces existing files, and does not run the restored ROM. Allow 40 MiB of free space.

The supported 236,940,011-byte image must match the entire expected SHA-256.
GD SHA-256    9be8db03c0f75415373937545786ac6f6b9d12627f0f0584ff9f2f5cd414cf8e
ROM SHA-256   bc4311a5fa6963350996e117a295559d86aed2fd9a4f17bcd70ba0634a94625e
Version 0.8.3 updates all 35 opponent cars in bumper view. Their sprites were rendered
from a camera 0.98 m above the road, 9 m from the car. The game adjusts wheel positions
to follow the road.
New cards start with HILLS NORMAL and HILL SPEED ON.
Existing cards keep their settings. Cards without stored preferences start with HILL SPEED OFF.
Change HILL SPEED under CARD OPTIONS. Press A to save or B to cancel.
Slope affects speed in offline battles only. Time Attack and link races keep their usual speeds.
The output file is 32 MiB.
The suggested filename is InitialD-GBA-v0.8.3.gba.
Start the new ROM from power-on. Avoid loading a save state from an earlier build.
Back up your saves and set your flash cartridge save type to Flash 128 KiB.

The Windows EXE is unsigned. The Mac app has a local ad hoc signature and is not notarized.
If a security check blocks execution, stop and keep your security settings enabled.
The shared code and package were tested on Linux. Native GUI testing is pending.
Unofficial fan project. Keep your GD image and the restored ROM private.
