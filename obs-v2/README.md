# Streamdelay V2 for OBS

One OBS Studio window provides an adjustable delayed video feed through the standard **OBS Virtual Camera** device. The Streamdelay dock controls that feed.

## Install on Windows x64

1. Close OBS Studio. Extract the ZIP. Copy the entire **streamdelay-v2** folder into **%ProgramData%\obs-studio\plugins**. Windows may ask for administrator permission.
2. Open OBS Studio 33.0.3 and select **Docks → Streamdelay**. OBS Virtual Camera must already be installed. The normal OBS Studio installer includes it.
3. In **Settings**, choose **Delay** using the slider or type an exact number of seconds. The range is 1–120 seconds and the default is 30. The menu also contains **Buffer resolution**, **Buffer quality**, and **Pixelation strength**.
4. Set up the OBS Program scene, then click **Arm camera**. The webcam starts after the full selected delay. In the receiving application, select **OBS Virtual Camera** once the dock says **Live**.
5. Use **Pixelation off/on** and the strength slider to change the live delayed output. Delay, resolution, and quality changes take effect the next time you arm. The dock saves your settings between OBS sessions.
6. Press **CUT FEED** to stop the camera and discard the buffer. Arm again to refill it using your selected delay.

Use the Streamdelay dock to start this feed. OBS's regular **Start Virtual Camera** control sends the output configured in OBS's own Virtual Camera settings.

The plugin sends video only. It preserves the Program output's aspect ratio and caps buffered video at the selected resolution and 30 unique frames per second. The buffer stores up to 256 MiB of compressed frames in RAM. Lower the resolution or quality when longer delays need more memory. The plugin cuts the feed if its buffer fills or the picture stops arriving. A receiving app can retain a frame it has already received.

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
