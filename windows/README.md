# Streamdelay for Windows

Streamdelay runs alongside OBS Studio as a local SRT relay. The Windows x64 ZIP includes the compiled app, its native addon, and Node.js 22.24.0.

## Start the relay

1. Install [GStreamer 1.28.9 for Windows, MSVC x86_64](https://gstreamer.freedesktop.org/download/#windows). Choose **Runtime**. The launcher checks the standard per-user and system-wide install locations. For a custom install, point the environment variable **GSTREAMER_1_0_ROOT_MSVC_X86_64** at the directory containing GStreamer's **bin** folder.
2. Extract the whole Streamdelay ZIP into a writable folder. Double-click **Start Streamdelay.cmd**. First launch creates **config.toml** with a unique API key. Close and reopen Streamdelay after editing that file.
3. In OBS, open **Settings → Stream**, select **Custom** as the service, and set **Server** to **srt://127.0.0.1:5000?mode=caller**. Leave the stream key blank. Use H.264 video, AAC audio, and a two-second keyframe interval. Match OBS's output resolution to the **width** and **height** in **config.toml**.
4. Connect a downstream SRT receiver to **srt://127.0.0.1:5001?mode=caller** and click **Start Streaming** in OBS. For a local preview in OBS, use a Media Source with **Local File** cleared and that URL as its input. Keep the preview out of the live scene.

Both endpoints are loopback listeners by default. To send the delayed feed onward, set **outUri** in **config.toml** to your SRT destination or an **rtmp://** ingest URL with its stream key. Streamdelay defaults to a 15-second delay.

## Redact the stream

Run these PowerShell commands from the extracted folder. Set **$key** to the value of **apiKey** in **config.toml**.

~~~powershell
$headers = @{ 'Streamdelay-API-Key' = $key }
$status = 'http://127.0.0.1:8404/status'
Invoke-RestMethod $status -Method Patch -Headers $headers -ContentType application/json -Body '{"isCensored":true}'
~~~

That switches on pixelation and mutes the outgoing audio. To restore the feed, run the same command with **{"isCensored":false}**. The picture and audio stay redacted for one full delay interval after the restore command. Sending another censor command during that interval cancels the restore. A GET to the same endpoint with the same header returns the current state.

## Rebuild from source

Use Windows x64, Node.js 22.24.0, Visual Studio 2022 with Desktop development with C++, CMake 3.31, and the GStreamer 1.28.9 **Development** installation. Put CMake and the GStreamer **bin** folder on **PATH**, and set **PKG_CONFIG_PATH** to GStreamer's **lib/pkgconfig** folder.

From the Streamdelay checkout, build the pinned gst-kit C++ addon and its JavaScript bindings in a sibling directory.

~~~powershell
npm.cmd ci --ignore-scripts
git clone https://github.com/chromakode/gst-kit.git ../gst-kit
git -C ../gst-kit checkout --detach 3d67724ebe49c67b00cd8ad770787a86f6e6b05c
Push-Location ../gst-kit
npm.cmd ci --ignore-scripts
npm.cmd run build:ts
.\node_modules\.bin\cmake-js.cmd compile -G 'Visual Studio 17 2022' -r node -v 22.24.0
Pop-Location
Copy-Item ../gst-kit/dist node_modules/gst-kit/ -Recurse
New-Item -ItemType Directory -Force node_modules/gst-kit/build/Release | Out-Null
Copy-Item ../gst-kit/build/Release/gst_kit.node node_modules/gst-kit/build/Release/
npm.cmd run typecheck
npm.cmd run build
~~~

To stage the ZIP, copy **package.json** and **package-lock.json** into an empty staging folder and run **npm ci --omit=dev --ignore-scripts** there. Copy in **build**, the two gst-kit outputs at the paths above, **LICENSE**, and **example.overlay.png**. Place the official Node **node.exe** and **LICENSE** in **runtime**. Place **windows/launch.mjs** in **windows**, and copy **Start Streamdelay.cmd**, this README, and the Windows example TOML to the staging root. Zip the staging folder.
