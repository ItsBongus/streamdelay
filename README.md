# Streamdelay for OBS

Streamdelay V2 is a video-only plugin for OBS Studio 33.0.3 on Windows x64. It buffers OBS Program video and sends the delayed feed to OBS Virtual Camera. Everything runs in one OBS instance.

## Install

1. [Download the Windows ZIP](https://github.com/ItsBongus/streamdelay/releases/download/v2.5.1-obs33-windows/Streamdelay-V2.5.1-OBS33-Windows-x64.zip) and close OBS.
2. Extract the ZIP. Copy the `streamdelay-v2` folder into `%ProgramData%\obs-studio\plugins`. For portable OBS, use its `plugins` folder.
3. Open OBS and select **Docks → Streamdelay**. OBS remembers the dock’s position and visibility after restart.

## Use

1. Open the gear beside **Arm camera** to set delay, resolution, or JPEG quality. The default delay is 30 seconds. Changes apply the next time you arm.
2. Click **Arm camera**. The button counts down in seconds, then reads **LIVE**. Select **OBS Virtual Camera** in the receiving app.
3. Use **Pixelation** to pixelate the delayed feed. Adjust the strength with the gear beside it.
4. Press **CUT FEED** during the countdown or live output to stop the camera and discard the queued video. Arm again to resume. Changing profiles or scene collections also cuts the feed.

To assign a shortcut, open **Settings → Hotkeys** in OBS and find **Streamdelay CUT FEED**. It is unassigned by default. For background use, set **Settings → Advanced → Hotkeys → Hotkey Focus Behavior** to **Never disable hotkeys**.

[Plugin source and build instructions](https://github.com/ItsBongus/streamdelay/tree/obs-v2-windows/obs-v2) · [V1 SRT relay and HTTP API](https://github.com/ItsBongus/streamdelay/tree/obs-33-windows#streamdelay)
