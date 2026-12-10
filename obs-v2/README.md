# Streamdelay V2

Video delay for OBS Studio 33.0.3 on Windows x64. Requires the standard OBS Virtual Camera.

## Install

Close OBS. Copy **streamdelay-v2** from the ZIP to **%ProgramData%\obs-studio\plugins**, or the **plugins** folder in portable OBS. Open **Docks → Streamdelay**. OBS remembers the dock’s position and visibility after restart.

## Use

- The gear beside **Arm camera** opens delay (1–120 s, default 30), buffer resolution, and JPEG quality. Changes apply on the next arm.
- Click **Arm camera**. The button counts down in seconds, then reads **LIVE**. Select **OBS Virtual Camera** in the receiving app.
- **Pixelation** toggles the effect. Its gear opens the strength slider. Changes apply live.
- **CUT FEED** stops the camera and clears the buffer, including during the countdown. Profile or scene collection changes also cut the feed. Arm again to resume.
- **Streamdelay CUT FEED** is unassigned in **Settings → Hotkeys**. For background use, set **Settings → Advanced → Hotkeys → Hotkey Focus Behavior** to **Never disable hotkeys**.

The buffer holds up to 256 MiB at up to 720p and 30 fps. Lower resolution or quality if it fills. The regular OBS camera uses its own routing. A receiving app can retain frames already delivered.

## Build

Use the OBS 33.0.3 source, the Windows x64 Qt SDK from obs-deps 2026-10-23, CMake 3.24+, and Visual Studio Developer PowerShell.

~~~powershell
.\make-import-libs.ps1 -ObsBin 'C:\Program Files\obs-studio\bin\64bit' -Destination .\imports
cmake -S . -B build -A x64 -DOBS_SOURCE_DIR=C:/src/obs-studio -DOBS_IMPORT_DIR="$pwd/imports" -DCMAKE_PREFIX_PATH=C:/sdk/obs-qt6
cmake --build build --config Release
cmake --install build --config Release --prefix package
~~~

GPL-2.0-or-later. See **COPYING**.
