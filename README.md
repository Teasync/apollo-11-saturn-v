# Apollo 11 · Saturn V

A third-person reconstruction of AS-506 from the last minute on Launch Complex 39A to Columbia and Eagle coasting together toward the Moon. The simulation starts **20 seconds before liftoff**. Press **Space** to start the clock, or **D** for a guided flight you can interrupt at any time.

[![Saturn V lifting off from Pad 39A, seen from the lagoon](assets/site/stills/frame-529-1440.webp)](https://apollo-11-as506.teasync.chatgpt.site/flight.html?frame=529)

## Choose a way to fly

| File | Best use |
| --- | --- |
| [Open the simulation](https://apollo-11-as506.teasync.chatgpt.site/flight.html) | Play in your browser on a phone or computer. You can also [scan this QR code](Apollo-11-Phone.png). |
| [Download the offline player](https://github.com/Teasync/apollo-11-saturn-v/releases/latest/download/index.html) | Open the saved HTML file in a desktop browser. It includes the engine, art, audio and simulation data. |
| [Download the Cinema player](https://github.com/Teasync/apollo-11-saturn-v/releases/latest/download/Apollo-11-Cinema.html) | Open on a computer with generous graphics memory for the highest resolution launch cloud. Choose **Settings → Picture → Cinema**. |
| [Watch the film](https://apollo-11-as506.teasync.chatgpt.site/?film) | Two minutes in 1920 × 1080 at 24 frames per second, with two soundtracks, captions and chapters. |
| [Browse 37 camera views](https://apollo-11-as506.teasync.chatgpt.site/shots.html) | Pick a still to watch that moment or take over its camera in 3D. |

## Build from source

A standard build uses Python 3.10+, Clang with a WebAssembly target and either `wasm-ld` or the linker bundled with Rust. All inputs for the standard player are in this repository.

```sh
git clone https://github.com/Teasync/apollo-11-saturn-v.git
cd apollo-11-saturn-v
python3 build.py
```

Open `index.html` in your browser. See the [build guide](docs/build.md) for the Cinema cache, native tests, phone build and film tools.

## Using the player

The 3D player needs WebGL 2, hardware acceleration, WebAssembly and gzip decompression streams. Use a current browser. The standalone files work offline. The phone version streams the data it needs from the site. Its **Flight notes** open six selected exposures as interactive camera views. While watching the film on the site, pause and choose **Open in 3D** to explore any frame. Use **Film** to return to the same instant, or **Notes** to get back to the article that opened the view. For a larger view on a phone, rotate to landscape and tap the eye. You can also use your browser’s **Add to Home Screen** action. The site still needs a connection.

The [online camera index](https://apollo-11-as506.teasync.chatgpt.site/shots.html) links every shot to the film and to its live camera. Choose **Shots** to go back. On a phone, leave **Picture** on **Adaptive** and pause to let the image sharpen. For longer sessions turn on **Low power**. The [phone guide](docs/phone.md) covers the frame-rate meter and how to hear the exterior microphones.

On the site, tap the waveform next to **CC** and choose **Exterior only** to hear the engines without the countdown. In the complete MP4, select **Exterior sound only** to turn off the voices. Two optional subtitle tracks provide speech captions and a guide to the shots. Players vary in their support for chapters, alternate audio and subtitles.

For a short listening test, [start at the press site](https://apollo-11-as506.teasync.chatgpt.site/flight.html?frame=684) with headphones. The rocket is climbing but the roar is still on its way. Play at 1× to hear it arrive.

## Camera and playback

| To do this | Use |
| --- | --- |
| Ground • Flyby • Orbit | **1** • **2** • **3**, or the camera tabs |
| Look around or orbit | Drag. Scroll or pinch to zoom. |
| Move along the vehicle | Shift-drag or drag with two fingers |
| Inspect a part in Orbit | Double-click or double-tap it |
| Restore framing | **R** or the curved arrow |
| Choose a station or a pass | Open the camera position menu in Ground or Flyby |
| Follow a stage | Open the vehicle name and choose a target |
| Play or pause | **Space** or **K** |
| Play backward or forward | **J** or **L** |
| Speed from 0.1× to 1,000× | **↓** or **↑**, or choose the speed next to the controls |
| Move 5 seconds, or 1 minute with Shift | **←** or **→** |
| Pause and step by 1/30 of a second | **,** or **.** |
| Choose an event, or jump to the previous or next one | **E**, **[**, **]** |
| Enter mission time | **G** or tap the clock. Use elapsed seconds or hours, minutes and seconds. Negative times are in the countdown. |
| Earliest or latest view | **Home** or **End** |
| Live highlights | **D** or the filmstrip. Move the camera to take control. |
| Telemetry • hide the interface • fullscreen | **T** • **H** • **F**. Tap the picture to restore hidden controls. |
| Mute • save a PNG • controls guide | **M** • **S** • **?** |

The rail gives short events more room than the long orbital coasts. Shift-drag for precision on a computer. On the phone site, drag along the rail and slide upward while holding it to change to 50 ms per pixel, then 5 ms per pixel. On a slow connection the mission clock waits for the requested scene. A horizontal drag in the picture changes the camera.

**High** and **Cinema** refine a paused view when floating-point rendering and filtering are available. Hold the camera still after a zoom. High normally freezes the scene and combines four rays at each pixel. Cinema uses denser volumetric sampling and can trace reflections in orbital close-ups. Its automatic shutter takes 32 samples, shortening the exposure for fast movement. **Adaptive** varies resolution on the fly. **Performance** lowers it and reduces the cost of the volume passes.

Open **Settings → Paused camera** to set aperture and shutter speed. Try **1/48 s** to see the motion of the ice or **Freeze** to resolve individual flakes. The center of the frame determines focus. A lower ƒ-number gives shallower depth of field. A ring around Settings shows exposure progress. Saving waits for the finished exposure, up to 48 samples. Moving the camera or the playhead cancels a pending capture.

## A few shots worth trying

1. Pick **Ground → East camera**. Watch the front of the steam moving across the field while the rocket is still restrained. For a sound comparison, switch off **NASA countdown** in **Settings**. Try **Service road**, then rewind and try **Press site**. From 5.67 km away the sound of the engines takes roughly 16 seconds to arrive.
2. Pause at **T+6.30** and move down to the engine bells in **Orbit**. Watch ice flakes cross in front of the dark exhaust next to the brightly lit plume.
3. Use **Flyby → Transonic pass**, slow to **0.25×**, and rewind across Mach 1. A small change of angle can reveal the way air density bends the view through the condensation. Return to **1×** for the [shock and trailing roar](docs/simulation.md#sound-and-time) at **Max Q pass**.
4. Go to **First-stage separation**. In **Orbit**, follow **S-IC** and keep the departing vehicle in view. Reverse across the event, then follow the upper stages. The **First-stage impact** event picks up the spent stage near the ocean.
5. Choose **Orbital sunrise**. The event frames the horizon. Move the camera to take over. Skip to **Translunar burn** for the second firing of the third stage.
6. Jump to **Spacecraft separation**. Follow Columbia through its turnaround, then switch to the lunar module to see the approach from Eagle. For the final release, go to **Lunar module extraction**.

## Under the hood

The custom C++20 engine owns the flight, separate bodies, camera optics, mesh construction, atmospheric state, lighting, gas motion and sound synthesis. WebGL 2 shaders form the image. JavaScript handles interaction, resource loading, Web Audio and the graphics API. All camera modes and the film use the same scene.

* [How the simulation works](docs/simulation.md) covers the evidence, model and approximations.
* [Build, render and verify](docs/build.md) covers local builds, the baked volumes, the film and the static site.
* [Source imagery, credits and generation prompts](assets/README.md) lists the surface maps, weather data, radio recordings and licenses.

The simulation reconstructs the flight for visual exploration. It is unsuitable for guidance, flight planning or engineering decisions.
