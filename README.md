# Streamdelay for OBS

Streamdelay V2 is a video-only plugin for OBS Studio 33.0.3 on Windows x64. It buffers OBS Program video and sends the delayed feed to OBS Virtual Camera. Everything runs in one OBS instance.

## Install

1. [Download the Windows ZIP](https://github.com/ItsBongus/streamdelay/releases/download/v2.3.0-obs33-windows/Streamdelay-V2.3-OBS33-Windows-x64.zip) and close OBS.
2. Extract the ZIP. Copy the `streamdelay-v2` folder into `%ProgramData%\obs-studio\plugins`. For portable OBS, use its `plugins` folder.
3. Open OBS and select **Docks → Streamdelay**.

## Use

1. Set the delay in the dock’s **Settings**. The default is 30 seconds. Changes apply the next time you arm.
2. Click **Arm camera** in the Streamdelay dock. When the buffer is ready, select **OBS Virtual Camera** in the receiving app.
3. Use **Pixelation** to pixelate the delayed feed. Adjust the strength in the dock’s **Settings**.
4. Press **CUT FEED** to stop the camera and discard the queued video. Arm again to start a fresh delay. Changing profiles or scene collections also cuts the feed.

To assign a shortcut, open **Settings → Hotkeys** in OBS and find **Streamdelay CUT FEED**. It is unassigned by default. For background use, set **Settings → Advanced → Hotkeys → Hotkey Focus Behavior** to **Never disable hotkeys**.

[Plugin source and build instructions](https://github.com/ItsBongus/streamdelay/tree/obs-v2-windows/obs-v2) · [V1 SRT relay and HTTP API](https://github.com/ItsBongus/streamdelay/tree/obs-33-windows#streamdelay)
