# Streamdelay V2

Video-only delay for OBS Virtual Camera. Tested on OBS Studio 33.0.3 for Windows x64.

## Install

Close OBS. Extract the ZIP and copy the **streamdelay-v2** folder to **%ProgramData%\obs-studio\plugins**. For portable OBS, use **plugins** in the portable folder. Open **Docks → Streamdelay**.

## Use

- **Arm camera** fills the buffer and starts OBS Virtual Camera. Select **OBS Virtual Camera** in the receiving app.
- **CUT FEED** stops the camera and clears the buffer. Use **Arm camera** to refill it.
- Assign **Streamdelay CUT FEED** in **OBS Settings → Hotkeys**. It is blank by default. For background use, set **Settings → Advanced → Hotkeys → Hotkey Focus Behavior** to **Never disable hotkeys**.
- **Settings** also sets delay (1–120 seconds, default 30), buffer resolution and quality, and pixelation strength. Buffer settings apply on the next arm. Pixelation changes live. Settings persist across OBS restarts.

Start the camera from the Streamdelay dock to use the delayed feed. The regular OBS camera button uses OBS's own camera routing. A receiving app can retain a frame it already received.

The buffer uses up to 256 MiB of RAM and supports up to 720p at 30 unique frames per second. Lower resolution or quality for longer delays if the buffer fills.

## Build

Use the OBS 33.0.3 source, the Windows x64 Qt SDK from obs-deps 2026-10-23, CMake 3.24+, and Visual Studio Developer PowerShell.

~~~powershell
.\make-import-libs.ps1 -ObsBin 'C:\Program Files\obs-studio\bin\64bit' -Destination .\imports
cmake -S . -B build -A x64 -DOBS_SOURCE_DIR=C:/src/obs-studio -DOBS_IMPORT_DIR="$pwd/imports" -DCMAKE_PREFIX_PATH=C:/sdk/obs-qt6
cmake --build build --config Release
cmake --install build --config Release --prefix package
~~~

GPL-2.0-or-later. See **COPYING**.
