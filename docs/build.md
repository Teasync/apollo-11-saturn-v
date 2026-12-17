# Building Apollo 11

[Player guide](../README.md) · [Simulation and sources](simulation.md) · [Art and audio credits](../assets/README.md)

All commands below run from the project root in a POSIX shell. The finished HTML files work without a server or build tools. The repository includes the precomputed fields for the standard player. The larger Cinema pad cache is a separate release asset.

## Desktop players

Use Python 3.10 or newer, Clang with C++20 and the wasm32 target, and LLVM’s `wasm-ld`. The builder can also use the linker in a local Rust toolchain. Set `CXX` or `WASM_LD` to select a compiler or linker. No WebAssembly SDK is needed.

```sh
python3 build.py
python3 tests/native.py
```

For Cinema, download [pad.gz](https://github.com/Teasync/apollo-11-saturn-v/releases/latest/download/pad.gz) into `assets/cinema/` or [recompute the cinema field](#regenerating-physical-fields). Keep the smaller `assets/pad.gz` in place.

```sh
mkdir -p assets/cinema
curl -fL https://github.com/Teasync/apollo-11-saturn-v/releases/latest/download/pad.gz -o assets/cinema/pad.gz
python3 build.py --full-pad assets/cinema/pad.gz --output Apollo-11-Cinema.html
python3 tests/native.py --full-pad
```

The builds produce `engine.wasm` and `engine.full.wasm`. The standard build also compiles `smoke-worker.wasm` for the phone site. Each HTML file embeds the corresponding engine, interface, shaders, fonts, maps, audio and compressed fields. Use `--pack` to keep existing Wasm when editing only JavaScript, styles, GLSL or media. Recompile both engines after any change under `engine/`. The Cinema build needs its own engine because the field dimensions determine the memory layout.

The native suite checks the trajectory, image geometry, time reversibility, independent bodies, optics, delayed sound, frost, ocean, reflections, gas dynamics and both compressed smoke archives. To run a single case, use `python3 tests/native.py --only physics`.

## Browser tests

The rendering tools use Node.js, Playwright, Sharp and a WebGL 2 browser. This build used Node 24, Playwright 1.62 and Sharp 0.35. On macOS the harness uses Chrome and ANGLE Metal. Elsewhere set `CHROME_PATH` to a Chromium executable or install Playwright’s Chromium. If the JavaScript dependencies are missing, install them in a scratch directory. Keep the same shell for the following sections.

```sh
export SHOTS="$(mktemp -d)"
npm install --prefix "$SHOTS/deps" playwright sharp
export NODE_PATH="$SHOTS/deps/node_modules"
export PLAYER_PATH="$PWD/index.html"
export SIZE=1280x720
node tests/film-optics.cjs
node tests/shutter.cjs
node tests/shutter.cjs engine.full.wasm
node tests/mobile-geometry.cjs
node tests/pressure.cjs
node tests/telephoto.cjs
SOUND_ONLY=1 node tests/audio.cjs
node tests/player.cjs
node tests/flyby.cjs
node tests/stills.cjs
node tests/device.cjs
node tests/replay.cjs
node tests/impact.cjs
PLAYER_PATH="$PWD/Apollo-11-Cinema.html" node tests/steam-light.cjs
PLAYER_PATH="$PWD/Apollo-11-Cinema.html" node tests/habitat.cjs
SIZE=756x472 node tests/motion.cjs east --wall
node tests/smoke-front.cjs east
```

`SHOTS` holds captures and other intermediate files. Point it to a persistent directory with ample disk space for long renders. `tests/shutter.cjs` uses the Wasm engine to check exposure timing, motion and cancellation. `tests/mobile-geometry.cjs` checks all touched triangles against their original indices and vertex bytes. The internal test API exists only with `?test` in the URL. `tests/replay.cjs` compares framebuffer bytes after visiting the same times in reverse order. `tests/film-optics.cjs` checks portrait framing and pinch response. Give it two Wasm files to compare all 2,880 widescreen camera, draw and telemetry buffers across builds. You can repeat the browser checks with `PLAYER_PATH="$PWD/Apollo-11-Cinema.html"`.

The [exhaust check](../tests/telephoto.cjs) captures the press-site camera around maximum dynamic pressure, including its maximum zoom. It counts pixels that differ sharply from their neighbors. A second set of views checks for a luminous column behind the engines and stray flame along the outside of the booster. The test writes all nine pictures to `SHOTS`. Inspect them for broad bands in the smoke, which the pixel count alone can miss.

The [sound check](../tests/audio.cjs) renders the Web Audio graph without opening the speakers. It checks ignition, the delayed roar, the supersonic pass, first-stage impact, rewind and orbital silence. It then switches cameras and playback direction at 44.1 kHz with 20 updates per second and 48 kHz with 30 updates per second. The checks measure peak level, compare output levels between runs and verify that the old sound dies away after pausing, muting and jumping to space.

The [landscape check](../tests/habitat.cjs) takes pictures from the access roads, the tower, the coast and a camera level with the field. It measures motion in the nearest grass, leaves the grass camera and returns to check identical pixels. The nine-sample exposures use a 1792-pixel wide frame by default.

## Regenerating physical fields

The launch area uses a 256 by 256 vegetation mask at 12 m spacing. To rebuild `engine/thickets.inc` after changing the source aerial photograph, run `node tools/canopy.cjs` with Sharp available, then rebuild the desktop engines. The estimator uses local brightness, contrast and the fraction of green pixels. The C++ code excludes water and keeps clear strips for the pad, crawlerway and service roads.

[tools/bake.py](../tools/bake.py) builds native C++ solvers and writes their results to the requested directory. It uses gzip and temporary staging files. Each target can be regenerated independently. Using `--compare` checks the SHA-256 of the uncompressed bytes against the supplied assets before writing. Floating-point behavior can depend on the toolchain and CPU. Leave off `--compare` when changing a solver or building on different hardware.

```sh
python3 tools/bake.py --out "$SHOTS/fields" --compare eddies shear shroud
python3 tools/bake.py --out "$SHOTS/fields" atmosphere insulation stream sonic
python3 tools/bake.py --out "$SHOTS/fields" vents start
python3 tools/bake.py --out "$SHOTS/fields" pad cinema
```

| Targets | Calculation |
| --- | --- |
| `atmosphere`, `insulation`, `eddies` | Seven scattering orders, crumpled thermal blankets, and the small-scale velocity field |
| `shear`, `shroud`, `stream` | Periodic plume mixing, annular exhaust, and the pressure-dependent mean jet |
| `sonic` | The fine transonic pressure solution followed by moisture transport |
| `vents`, `start` | The full minute of prelaunch vapor and the short, dense engine start sequence |
| `pad`, `cinema` | Two sampling densities from the same moving launch grid, 209 and 255 stored states |

`all` runs every target. Selecting `pad cinema` in one invocation shares the expensive 320 × 180 × 488 solve. The raw run contains 358 volumes, 14 per second, T−6.5 through T+19. The packer uses shorter time intervals near launch and longer ones as the cloud slows. To reuse a previous calculation, supply `--pad-source DIR` containing `0000.vol` through `0357.vol`, or `--sonic-source FILE` containing the fine pressure solution. Inspect the results before copying them into the corresponding paths under `assets/` and repacking the players.

The following regeneration steps are also optional. They replace the named project data. They require NumPy, and `weather.py` additionally needs numcodecs. The ephemeris and weather tools use the network for missing inputs. Earth observations and redistribution terms are in the [asset notes](../assets/README.md).

```sh
python3 tools/fit_ascent.py > "$SHOTS/boost.inc"
cp "$SHOTS/boost.inc" engine/boost.inc
python3 tools/ephemeris.py "$SHOTS/sky-data"
python3 tools/weather.py "$SHOTS/weather-data" --fetch
node tools/terrain.cjs
clang++ -std=c++20 -O3 tools/dither.cpp -o "$SHOTS/dither"
"$SHOTS/dither" > engine/dither.inc
```

The terrain pass uses the supplied aerial maps to classify water and encode shoreline distance and vegetation data. `tools/thermal.py` documents the fit from the CIE standard observer data to the radiance function in the volume shader.

## Rendering the film

Use a machine with hardware WebGL 2, multisampling and floating-point color attachments. Reserve roughly 50 GiB in the render directory for full-size PNGs and the H.264 viewing copies. Additional storage for ProRes and the separate HDR render is listed below. FFmpeg needs libx264, the AAC and subtitle encoders, and the PSNR and SSIM filters. Set `FFMPEG` to the binary path if it is outside the search path. The edit lives in [sequence.cjs](../tools/film/sequence.cjs). Its 37 shots cover 120 seconds, with 60,780 distinct shutter and lens samples across 2,880 frames. The film is 24 fps. Mission time can run faster or slower within a shot.

Keep a fixed copy of the player throughout a render. The image directory also records the camera path, renderer settings and hashes. The browser viewport in `SIZE` is independent of `FILM_SIZE`, which defaults to 3840 × 2160. To check composition first, run the optional small sample below in its own directory.

```sh
cp Apollo-11-Cinema.html "$SHOTS/player.html"
export PLAYER_PATH="$SHOTS/player.html"
export SIZE=1040x660
TAG=sample FRAMES='[128,346,585,1290,2466,2820]' FILM_SIZE=1280x720 SAMPLES=3 node tools/film/finish.cjs
```

Render the complete film and verify frame integrity and continuity. This can take many hours. The supervisor closes the browser between shots. Repeating the command with an unchanged player and edit resumes an interrupted run. Use a fresh `TAG` after changing the inputs. Avoid simultaneous GPU stress tests during the main render.

```sh
export TAG=master
node tools/film/finish.cjs
CHECK_HASH=1 node tools/film/audit.cjs "$SHOTS/master"
```

The soundtrack uses the simulation’s computed propagation delays and the exterior sound at the camera positions in the edit. Web Audio renders independent lead-ins and tails at 48 kHz. The close F-1 microphone continues for three seconds beyond the picture cut. The mix uses these overlaps, adds the fine umbilical release sounds, and places the included NASA radio edits at their original speaking speed. Run this after the picture render or separately. The audio-only test harness loads the built Wasm engine and the current sound graph with WebGL disabled. Omit `SOUND_ONLY` to test the bundled player instead.

```sh
SOUND_ONLY=1 MIX_DIR=mix node tools/film/soundtrack.cjs
clang++ -std=c++20 -O2 tools/film/lines.cpp -o "$SHOTS/lines"
"$SHOTS/lines" > "$SHOTS/mix/cables.csv"
python3 tools/film/mix.py "$SHOTS/mix"
```

[restore.py](../tools/film/restore.py) records how the fourteen local radio excerpts were prepared. Its first argument is a folder of original recordings. Add `--fetch` to retrieve missing material. See the [radio log](../assets/film/radio/playlist.json) for exact sources and source times.

The local film and the single phone stream are both 1080p H.264 with a Rec. 709 transfer after the engine’s HDR integration and film response. The local file contains both mixes, chapters, dialogue captions and a timed shot guide. The site adds the exterior mix when packaging the stream. Keep the original PNG sequence and mix folder until verification finishes.

```sh
python3 tools/film/encode.py "$SHOTS/master" "$SHOTS/mix" Apollo-11-HD.mp4 --profile hd
python3 tools/film/encode.py "$SHOTS/master" "$SHOTS/mix" "$SHOTS/stream.mp4" --profile web1080
python3 tools/film/verify.py "$SHOTS/master" Apollo-11-HD.mp4 --profile hd --compare
python3 tools/film/verify.py "$SHOTS/master" "$SHOTS/stream.mp4" --profile web1080 --compare
```

On macOS, `swift tools/film/check-apple.swift Apollo-11-HD.mp4` also checks native playback, track selection and seek results.

The optional [quality check](../tools/film/quality.py) needs NumPy and an FFmpeg build with libvmaf. It compares the decoded SDR video with the original stills at the same viewing resolution, reports the mean and worst score per shot and can write all the measurements to JSON.

```sh
python3 tools/film/quality.py "$SHOTS/master" "$SHOTS/stream.mp4" --json "$SHOTS/stream.vmaf.json"
```

For an independent check of the full exports, [check-mix.py](../tools/film/check-mix.py) decodes the audio and compares it with the 48 kHz mixes. It checks for overloads, changed dialogue, a timing offset, missing radio and exterior sound in the orbital shots. It also measures integrated loudness, loudness range and true peak. A mono check averages the left and right channels and measures how much power is lost to cancellation in the rumble, upper bass and crackle. It considers one-second intervals within 22 dB of each band's peak during the first 54 seconds. Use FFmpeg with the `ebur128` filter and NumPy.

```sh
python3 tools/film/check-mix.py "$SHOTS/mix" Apollo-11-HD.mp4
python3 tools/film/check-mix.py "$SHOTS/mix" "$SHOTS/stream.mp4" --single
```

The 1080p release is complete at this point. Continue to the [camera index](#camera-index) for stills and the site. The two additional workflows below describe optional engine capabilities and are outside the HD release.

### Optional editing copy

To keep full chroma and a 24-bit stereo mix in an editing timeline, use the optional ProRes 4444 export. It uses the display-ready RGB frames. Changing to a 4:4:4 codec preserves color resolution but cannot recover brightness already compressed into the SDR image. This export takes about 17 GB. It carries one mixed soundtrack and omits the subtitles and chapter tracks.

```sh
python3 tools/film/encode.py "$SHOTS/master" "$SHOTS/mix" Apollo-11-Master.mov --profile prores
python3 tools/film/verify.py "$SHOTS/master" Apollo-11-Master.mov --profile prores --compare
```

### Optional second render for HDR displays

This is an independent render from the floating-point scene. Keep the same player, shaders and edit as the first render. Leave `SHOTS` and `PLAYER_PATH` as set above. The second render reads the first render’s `film.json` and `frames.ndjson` for matching. The PNGs are used for the SDR copies and the site’s stills. Allow an additional 55 GiB for the separate PQ sequence. The C++ tool needs zlib and a little-endian machine. FFmpeg needs libx265 with 10-bit input, the zscale filter, the filter_units and trace_headers bitstream filters, and HEVC support.

```sh
export PLATES="$SHOTS/plates"
clang++ -std=c++20 -O3 tools/film/hdr/plates.cpp -lz -o "$PLATES"
node tests/hdr.cjs
export SDR_REF="$SHOTS/master"
TAG=print-pq node tools/film/hdr/render.cjs
python3 tools/film/hdr/audit.py "$SHOTS/print-pq" --reference "$SDR_REF" --hash --decode
python3 tools/film/encode.py "$SHOTS/print-pq" "$SHOTS/mix" Apollo-11-HDR.mp4 --profile hdr
python3 tools/film/verify.py "$SHOTS/print-pq" Apollo-11-HDR.mp4 --profile hdr --compare
python3 tools/film/hdr/scope.py "$SHOTS/print-pq" 25 423 584 1119 2016 2820 --movie Apollo-11-HDR.mp4
```

The optional `scope.py` check uses NumPy to decode selected plates. It reports how much of each frame exceeds diffuse white and the area near peak brightness. It compares the source RGB signal with the decoded film in ten-bit PQ units, including the effects of chroma subsampling.

The calibration test uses an independent 4K chart. It checks all 16 reference levels after HEVC decode and deliberately damages temporary packets to verify error detection. The renderer also checks a 16-step ramp on the GPU, checks the edit against the SDR render and records frame light levels. The final checks cover the decoded PQ picture, chroma, audio, captions, chapter boundaries and HDR10 metadata. See [Light, lens and landscape](simulation.md#light-lens-and-landscape) for the transfer functions.

### Revising selected shots

When the edit stays locked and only some views need a new render, keep both self-contained players. Use the original as `PLAYER_PATH` and the updated one as `RETAKE_PLAYER`. The following example assumes an intact original master, a compiled plate writer and two unused output directories on the same volume. It uses the 14 shots selected for the steam and water revision.

```sh
export PLAYER_PATH="$SHOTS/original-player.html"
export RETAKE_PLAYER="$PWD/Apollo-11-Cinema.html"
export SDR_REF="$SHOTS/print-709"
export CUTS='[0,1,2,4,5,6,7,9,10,11,12,14,15,16]'
node tools/film/retakes.cjs "$SHOTS/master" "$SDR_REF" "$RETAKE_PLAYER" "$CUTS"
TAG=print-pq node tools/film/hdr/render.cjs
unset CUTS
CHECK_HASH=1 node tools/film/audit.cjs "$SDR_REF"
node tools/site/shots.cjs render "$SDR_REF" --retakes-from "$SHOTS/master"
node tools/site/moments.cjs render "$SDR_REF"
TAG=print-pq node tools/film/hdr/render.cjs
python3 tools/film/hdr/audit.py "$SHOTS/print-pq" --reference "$SDR_REF" --hash --decode
```

The [assembly tool](../tools/film/retakes.cjs) links the unchanged frames and records the SHA-256 of the revised renderer. For each retake the same floating-point exposure supplies the two display versions. The second invocation resumes the remaining HDR work with the original renderer. Use `"$SDR_REF"` as the input for the SDR encode, comparisons and camera index. The album option above checks an existing picture against the first render's hash before replacing it. An edited still stops the export.

For a new render from this source tree, the current standalone player already includes the revised materials and volumes. Use the complete sequence workflow above for both outputs.

## Camera index

The film editor exports its camera curves to [the two offline players](../web/05-film-clock.js). Running `node tools/site/shot-clock.cjs --check` recomputes all 2,880 frames and verifies that copy. When the edit changes, regenerate the curves with `node tools/site/shot-clock.cjs --write` and rebuild the players. The site checks them again as part of its build.

Each entry in [the selection](../tools/site/shots.cjs) uses an exposure number within its shot. Render the complete SDR sequence and run the following commands before deleting any of the input PNGs. The exporter checks source hashes and refuses to replace a still with a different file. It leaves the UHD images in `Stills`, embeds the smaller previews in `Stills/index.html` for offline viewing, and puts the web previews under `assets/site/shots`. A rebuild of the site can reuse these previews without the original sequence.

```sh
node tools/site/shots.cjs render "$SHOTS/master"
node tests/camera-views.cjs
```

Keep the `Stills` folder next to the two HTML players for offline camera links. A direct link, such as `index.html?frame=585`, works with any zero-based frame from 0 through 2879. On the site use `flight.html?frame=585`.

## Building the phone site

The static build in `sites/apollo-11/dist` uses the standard Wasm engine. It shares the C++ cameras, mission data, shaders and time keys with the offline experience. Maps and simulation fields are split by mission time and device type. Every page is independent of the development server. The site requires HTTPS or a local browser testing context for the full set of integrity checks.

The home page has three original camera renders in [assets/site](../assets/site). Recreate them with the Cinema player selected above. Flight notes and the camera index use the audited film sequence as their source. Prepare the camera index above for a full two-minute release. After generating the stills, package the site with the stream. The site builder remuxes the encoded video and audio into independent MPEG-4 fragments and checks packet times and hashes against the input movie.

```sh
POSTERS="$PWD/assets/site" node tools/site/poster.cjs
node tools/site/moments.cjs render "$SHOTS/master"
python3 tools/site/pack.py --cache "$SHOTS/map-cache" --film "$SHOTS/stream.mp4" --exterior "$SHOTS/mix/exterior.wav"
node tests/site-blocks.cjs
node tests/site-release.cjs
python3 tools/film/check-mix.py "$SHOTS/mix" sites/apollo-11/dist/movie-*/mic.m3u8 --exterior
node tests/phone-fields.cjs
node tests/phone-pacing.cjs
node tests/stage-sheets.cjs
node tests/launch-cache.cjs
node tests/mobile-geometry.cjs
python3 -m http.server 8639 --bind 127.0.0.1 --directory sites/apollo-11/dist
```

The last command serves a private preview on the same computer. Visit [the preview](http://127.0.0.1:8639/). Keep the server running while using a second terminal with the same `SHOTS` and Node environment. Stop the preview with Control-C. Deploy only the contents of `dist` to static HTTPS hosting. Keep subdirectories, filename case, and media extensions intact. Serve playlists as `application/vnd.apple.mpegurl`, film segments as `video/mp4` and subtitle files as `text/vtt`. The precompressed data files are binary assets and must reach the player intact.

```sh
export SITE_URL=http://127.0.0.1:8639/
node tests/site.cjs home live desktop
node tests/telephoto.cjs --site
node tests/site-touch.cjs
node tests/site-visibility.cjs
node tests/site-motion.cjs
node tests/site-motion.cjs --fallback
node tests/site-stage.cjs
node tests/site-waves.cjs
node tests/site-ignition.cjs
node tests/site-endurance.cjs
node tests/site-endurance.cjs --low
node tests/site-meter.cjs
node tests/site-loading.cjs
node tests/site-shutter.cjs
node tests/site-notes.cjs --return
node tests/site-index.cjs
node tests/site-film.cjs --full
node tests/site-film.cjs --full --stream
node tests/site-film.cjs --full --file
node tests/site-sound.cjs
node tests/site-terrain.cjs capture --portrait portrait
```

The tests exercise touch gestures, slow and interrupted loads, reversing time, deferred stills, graphics context recovery, navigation back to the film and a fallback on devices without segmented playback. The stream test deliberately damages a segment twice and stalls a prefetch during a jump. The portrait check writes a live view from every shot for visual review. For a first-frame or last-frame check set `PHASE=0` or `PHASE=1`.

The [staging test](../tests/stage-sheets.cjs) exercises the WebAssembly emission history in both directions. Supply a previous Wasm binary as an argument for a byte comparison of the CPU fields. The [GPU comparison](../tests/site-stage.cjs) measures optical density, remaining heat and final RGB differences on either side of first stage separation. It also tests switching the solver at the same mission time. Its readback timings deliberately wait for the GPU and are separate from playback measurements.

The [wave test](../tests/site-waves.cjs) checks all seven bands against the C++ transforms, the final image at the lagoon camera, a backward seek, pause and resource release. It reports CPU submission and synchronized readback separately. The [spray test](../tests/impact.cjs) follows the density field through both stages' water entries, including shadows and replay. The [steam test](../tests/steam-light.cjs) saves paired frames and shadow masks in `SHOTS`. Each mask displays three times the measured drop in brightness to make subtle shadows visible.

The [worker test](../tests/phone-fields.cjs) compares every decoded steam key and twelve jumps with the main C++ solver. The [ignition test](../tests/site-ignition.cjs) jumps seven times into the launch, resumes without waiting for the worker and measures requests met on time. The [pacing test](../tests/phone-pacing.cjs) simulates four refresh rates and several GPU completion patterns. The [playback test](../tests/site-motion.cjs) uses a touch viewport, samples ten stretches of real-time playback and checks five exhaust views against the full solver. The JSON logs in `SHOTS` record the time between submitted frames, the time spent in each render call and the picture size. Run with `--reference` on a previous build for a comparison. The [continuous playback test](../tests/site-endurance.cjs) records a full 188 seconds from countdown to the start of second stage ascent at 1×. It logs the elapsed time of each submitted frame, the resolution in use, resource requests and the number of gaps longer than 75 ms. A final idle check verifies that it restored the original picture resolution on pause. Presentation and power draw on a physical phone need separate measurement.

The [visibility test](../tests/site-visibility.cjs) holds camera, render size and simulation time fixed while it compares interactive distance filtering with full sampling. It reports RGB error and the fraction of pixels whose largest channel difference exceeds eight levels out of 255. It also checks shadow reuse against a forced redraw, advances the flight clock and tests the reverse seek. The [geometry test](../tests/mobile-geometry.cjs) checks that a second sweep back toward the launch site reuses the meshes already on the GPU.

### Apple browser checks

The film’s waveform menu shares one video stream between both soundtracks. On Apple devices, selecting **Exterior only** opens an [HLS audio rendition](https://www.rfc-editor.org/rfc/rfc8216.html#section-4.3.4.2.1). Other browsers can reuse the same encoded pictures with a small set of alternate audio packets and MP4 headers. The packer verifies the AAC and video timestamps. The [release check](../tests/site-release.cjs) reconstructs each fragment and compares the result to the remuxed reference. The [browser test](../tests/site-sound.cjs) samples the actual decoded output at countdown, liftoff and in orbit.

On macOS the [WebKit probe](../tests/webkit.swift) opens a private WKWebView on the loopback server. Run from the project root. A visible test can play the entire film in `watch` mode. If macOS has hidden the window during an unattended run, `OFFSCREEN=1` supplies timer callbacks for the graphics checks. The offscreen film check reads the native stream metadata, captions and seeks. Use a visible window for playback measurements.

```sh
swiftc -swift-version 6 tests/webkit.swift -o "$SHOTS/test-webkit"
"$SHOTS/test-webkit" touch
"$SHOTS/test-webkit" film
"$SHOTS/test-webkit" watch
```

The [Simulator harness](../tests/ios-probe.py) targets iOS 26 and later on Apple silicon. It needs an installed Xcode Simulator SDK and an iOS 26 or newer runtime. Use the **Simulator iOS** line from UIKit in the log for the runtime version. The WebKit user agent can contain a different number. The website runs independently of this test harness.

With the packaged site running on loopback port 8639 and an iPhone Simulator booted, set `DEVICE` to its identifier. Use the booted device’s own simulator set for the following commands.

```sh
python3 tests/ios-probe.py "$SHOTS"
xcrun simctl install "$DEVICE" "$SHOTS/FlightProbe.app"
for mode in touch pace endurance power film watch
do
    xcrun simctl launch --console "$DEVICE" local.flight.saturn.simulatorprobe "$mode"
done
```

`pace` logs frame intervals, CPU submission time, active field calculations and internal resolution through ignition, ascent and staging. `endurance` and `power` each follow the full 188 seconds from T−20 to T+168 at 1×, first with Adaptive and then with Low power enabled. [The same recorder](../tests/continuous.js) runs in the Chrome checks. Its rates describe drawing submissions. `megapixelsPerSecond` counts the main picture area only. `cpuMsPerSecond` counts elapsed time inside the render function, which can include waiting for the driver. The gap list gives each interval in milliseconds followed by its ending mission time in seconds. Test one player at a time with the Simulator in the foreground. The host Mac supplies the graphics hardware. A real phone is needed for temperature and battery measurements.

