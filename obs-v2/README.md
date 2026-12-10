# Streamdelay V2 for OBS

One OBS Studio window provides a 30-second delayed video feed through the standard **OBS Virtual Camera** device. The Streamdelay dock controls that feed.

## Install on Windows x64

1. Close OBS Studio. Extract the ZIP. Copy the entire **streamdelay-v2** folder into **%ProgramData%\obs-studio\plugins**. Windows may ask for administrator permission.
2. Open OBS Studio 33.0.3 and select **Docks → Streamdelay**. OBS Virtual Camera must already be installed. The normal OBS Studio installer includes it.
3. Set up the OBS Program scene, then click **Arm camera** in the Streamdelay dock. The dock counts down until the camera has a full 30 seconds of video. In the receiving application, select **OBS Virtual Camera** once the dock says **Live**.
4. Use **Pixelation off/on** to switch pixelation on the delayed output. Expand **Pixelation settings** to set the block size.
5. Press **CUT FEED** to stop the camera and discard the buffer. Press **Arm camera** to start a fresh 30-second countdown.

Use the Streamdelay dock to start this feed. OBS's regular **Start Virtual Camera** control sends the output configured in OBS's own Virtual Camera settings.

The plugin sends video only. It caps buffered video at 1280×720 and 30 unique frames per second, preserving the Program output's aspect ratio. The buffer is stored as compressed frames in RAM and cuts the feed if it runs out of space or the picture stops arriving. A receiving app can retain a frame it has already received.

For a portable OBS installation, put the **streamdelay-v2** folder into **plugins** in the portable OBS root.

## Build from source

Use the OBS Studio **33.0.3** source checkout, the x64 Windows Qt package from **obs-deps 2026-10-23**, CMake 3.24 or newer, and an x64 Visual Studio Developer PowerShell. Use this OBS release's installed binaries for the import libraries.

~~~powershell
.\make-import-libs.ps1 -ObsBin 'C:\Program Files\obs-studio\bin\64bit' -Destination .\imports
cmake -S . -B build -A x64 -DOBS_SOURCE_DIR=C:/src/obs-studio -DOBS_IMPORT_DIR="$pwd/imports" -DCMAKE_PREFIX_PATH=C:/sdk/obs-qt6
cmake --build build --config Release
cmake --install build --config Release --prefix package
~~~

The plugin source is licensed under GPL-2.0-or-later. See **COPYING**.
