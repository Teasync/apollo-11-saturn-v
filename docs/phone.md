# Phone performance

[Open the simulation](https://apollo-11-as506.teasync.chatgpt.site/flight.html) · [Player guide](../README.md) · [Simulation details](simulation.md#phone-playback)

In **Settings**, leave **Picture** on **Adaptive** to play through the launch. Pause to restore fine detail. Turn on **Low power · 20 fps** for longer sessions. The player remembers the switch on that device when browser storage is available. Choosing **High** or **Cinema** also keeps the heavier effects active during motion.

For a quick check on your own phone, open the [player with the performance meter](https://apollo-11-as506.teasync.chatgpt.site/flight.html?meter). Start the clock and leave telemetry visible. The meter shows the recent drawing rate, internal resolution and the current effect. The line covers the last two seconds. Peaks above the guide mean a longer interval between draws. The meter runs locally and cannot measure temperature or power. Use the [normal player](https://apollo-11-as506.teasync.chatgpt.site/flight.html) to hide it.

To watch the film without running the 3D engine, open [the two-minute film](https://apollo-11-as506.teasync.chatgpt.site/?film) and tap play. The video streams at 1080p. The simulation’s Low power switch has no effect on the film.

Tap the waveform next to **CC** for **Exterior only**. This switches off NASA radio and keeps the engine mix. The flight outside the atmosphere is silent in this mode. Choose **NASA radio + exterior** to hear the crew again. Changing the mix keeps your place and may briefly buffer.

## What changed

The browser already draws the terrain, metal, water, sky, shadows and volumetric light on the GPU. Profiling located two expensive jobs on the main thread.

* From T−4 through T−1.5 seconds the engine swept over the ignition volume twice to compute light propagation for each change of the gas field. The site now ships those results alongside the gas and velocity records. It costs about 4.4 MB of additional compressed data over the full flight. Tests compare every texel and all four reflection sources at all 81 recorded times with the original computation. The download at T−20 seconds is about 19 MB in either build.
* During ascent the engine rasterized hot gas and incandescent particles on the CPU. In motion the site now performs that step inside WebGL 2 on supported touch devices. This path uses a coarser 3D field. Five sample views from T+116 to T+161.3 showed root mean square differences of 0.21 to 0.74 on an 8-bit RGB scale at the same motion resolution. A paused Adaptive view goes back to the full field.

A worker prepares launch-cloud samples in advance. The player adjusts the number of pixels, shadow resolution and volume samples rendered in motion. The clock advances by elapsed time, so the flight keeps its timing even when a picture takes longer to draw.

During scene loading, the player builds the [engine pressure waves](simulation.md#sound-and-time) in short steps and yields to the browser between them. The first tap opens the audio device. Turn off **NASA countdown** to hear the exterior by itself. The low frequencies are easier to hear on headphones.

The GPU also updates the moving wave field on the coast. On iOS the site sends the indirect lighting volume as half-precision values. Each frame has 14 × 24 × 56 samples with four channels each. Packing those samples before upload cuts the transfer from 301,056 to 150,528 bytes. WebKit can copy them into their destination format directly. The solver keeps its full grid and the same lighting model.

## WebKit on iOS 26

The iPhone 16 Pro Simulator on iOS 26.4 played the 1080p film through WebKit from a local server. Over the measured 119.59 seconds after startup, WebKit reported 2,874 video frames, zero dropped frames and zero buffering events. The [probe](../tests/probe.js) checked nine jumps from the film to the corresponding camera. Switching soundtracks in both directions kept frame 346 and the selected captions or mission-time guide.

The [continuous test](../tests/continuous.js) ran the interactive simulation at normal speed from T−20 through T+168, including ignition, the transonic pass and first-stage separation. WebKit ran the stereo sound graph at 48 kHz during both tests. The test app muted output after the level meter. Each run used a 402 × 778 CSS pixel portrait view and returned to a 788 × 1,713 image on pause.

| Measurement | Adaptive | Low power |
| --- | ---: | ---: |
| Average drawing rate over 188 seconds | 29.68 fps | 19.99 fps |
| Ignition from T−4 to T+0 | 28.74 fps | 19.83 fps |
| First 10 seconds of flight | 29.84 fps | 20.00 fps |
| 95th percentile interval | 37 ms | 50 ms |
| Intervals longer than 75 ms | 3 | 2 |
| Main picture megapixels per second | 12.99 | 6.84 |
| CPU time inside the render call per second | 59.08 ms | 36.92 ms |

These figures measure frame submission. The worker had all 161 requested launch-cloud records ready in both runs. A jump directly to ignition can still take longer because the player has less time to prepare the data. The Simulator shares the Mac's processor and GPU. It cannot predict battery life or temperature on a physical phone. Playback over cellular or Wi-Fi also depends on the connection.

### Lighting transfer

On an iPhone 16 Pro Simulator running iOS 26.4, changing only that lighting transfer improved a short test at T−4.12 s from 15.2 to 28.2 fps. At T+3.92 s the same comparison went from 15.6 to 29.9 fps. The test kept the render size fixed at 261 × 567 in one WebKit process. It isolated the upload cost before the final vegetation update. A separate earlier cold start had stalls while the shaders and gas fields loaded.

## Chrome comparison

The test used Chrome 159 with Metal on an Apple M1 Pro, a 390 × 844 touch viewport and a device pixel ratio of 3. The old default drew every view at High. The new default adjusts the rendering load during playback and restores the 790 × 1,709 High picture on pause. Frame rates below measure the spacing of render calls while playing. The figures include time spent waiting for the GPU between calls. They exclude the initial load and seek for each sample.

| Starting mission time | Previous fps | Adaptive fps | Previous 95th percentile interval | Adaptive 95th percentile interval |
| --- | ---: | ---: | ---: | ---: |
| T−20 s | 39.3 | 30.2 | 29.5 ms | 34.9 ms |
| T−3.35 s | 10.2 | 29.8 | 185.9 ms | 34.9 ms |
| T+0.25 s | 14.8 | 29.2 | 128.9 ms | 34.7 ms |
| T+5.3 s | 11.9 | 30.0 | 105.3 ms | 34.4 ms |
| T+19.1 s | 34.6 | 30.2 | 31.7 ms | 34.8 ms |
| T+64.8 s | 29.3 | 30.1 | 37.8 ms | 34.1 ms |
| T+117 s | 10.9 | 30.2 | 100.7 ms | 34.7 ms |
| T+162.4 s | 11.3 | 27.2 | 107.5 ms | 50.1 ms |
| T+720 s | 21.9 | 30.0 | 49.4 ms | 34.9 ms |
| T+12,041 s | 19.0 | 30.0 | 57.5 ms | 34.9 ms |

Across these short runs, 103 of 458 measured intervals exceeded 75 ms in the previous version. None of 683 did in Adaptive. The three Low power runs averaged 20.0 fps. These results combine the scheduling, resolution, GPU and worker changes. The test did not measure a physical iPhone's display, temperature, battery life or performance under sustained load.

The [playback harness](../tests/site-motion.cjs) writes the underlying samples to the directory named by `SHOTS`. See the [build guide](build.md#building-the-phone-site) for the commands.
