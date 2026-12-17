# Reconstructing the flight

[Player guide](../README.md) · [Rebuild instructions](build.md) · [Sources for imagery, audio and weather](../assets/README.md)

## What the clock measures

The origin is 13:32:00 UTC on 16 July 1969 at Launch Complex 39A. First upward motion is 0.3 seconds later. The ignition command, the start solenoids, the rise in chamber pressure and the vehicle’s departure are separate cues. Look for the small cover leaving the tip of the tower at T−8.9. Its lanyards are visible before the major steam fronts reach the sides of the pad.

The [AS-506 Flight Evaluation Report](https://www.ibiblio.org/apollo/Documents/lvfea-AS506-Apollo11.pdf) supplies events, trajectory observations, engine data and the predicted impacts. See tables 2-2 and 4-1 through 4-5 and section 5.2. The [NASA mission timeline](https://www.nasa.gov/wp-content/uploads/static/history/SP-4029/Apollo_11i_Timeline.htm) provides an independent chronology. The [Saturn V sequence of events](https://www.nasa.gov/wp-content/uploads/static/history/afj/pdf/saturn-V-step-by-step.pdf#page=44) and [launch footage preserved by the National Archives](https://unwritten-record.blogs.archives.gov/2024/07/16/spotlight-apollo-11-launch-footage-july-16-1969/) help identify the relatively small movements before liftoff.

| Elapsed time | Milestone |
| ---: | --- |
| −00:01:00 | Beginning of the playable countdown |
| −00:00:08.90 | Ignition sequence |
| −00:00:06.40 | Center engine start command |
| −00:00:03.36 | Rise in thrust |
| 00:00:00.30 | First motion |
| 00:00:13.20 | Pitch and roll |
| 00:01:06.30 | Mach 1, roughly 7.8 km altitude |
| 00:01:23.00 | Maximum dynamic pressure, roughly 13.6 km |
| 00:02:15.20 | Center engine cutoff |
| 00:02:41.63 | S-IC outboard cutoff |
| 00:02:42.30 | S-IC separation, roughly 66.7 km |
| 00:02:44.00 | S-II ignition |
| 00:03:12.30 | Aft interstage release |
| 00:03:17.90 | Launch escape tower and boost protective cover released |
| 00:07:40.62 | S-II center engine cutoff |
| 00:09:08.22 | S-II outboard cutoff |
| 00:09:09.00 | S-II separation |
| 00:09:12.20 | S-IVB ignition |
| 00:11:39.33 | End of first S-IVB burn |
| 00:11:49.33 | Parking orbit insertion, roughly 191 km |
| 02:44:16.20 | Restart for translunar injection |
| 02:50:03.03 | Injection cutoff |
| 02:50:13.03 | Injection reference state, roughly 334 km |
| 03:17:04.60 | Columbia separation maneuver |
| 03:17:24.60 | Reconstructed start of the turn |
| 03:24:03.10 | Docking |
| 04:16:59.10 | Extraction of Eagle |
| 04:19:03.00 | End of the playable coast |

**Why some clocks differ.** The [NASA summary](https://www.nasa.gov/wp-content/uploads/static/history/SP-4029/Apollo_11i_Timeline.htm) lists spacecraft separation at 03:15:23. The later [Apollo 11 Mission Report, MSC-00171](https://www.nasa.gov/wp-content/uploads/static/history/alsj/a11/A11_MissionReport.pdf#page=117) and the [crew’s radio record](https://www.apollojournals.org/afj/ap11fj/03tde.html) place the maneuver around 03:17. The reconstruction uses the timed separation burn as its reference. Docking and extraction follow the mission report, including its fractional seconds. The exact camera viewpoints and fine relative motions are inferred. The cloud of retro-motor exhaust and the adapter panels are drawn from the positions of the separating bodies.

## Position, motion and replay

The world uses a spherical, rotating Earth. The axes at the pad point east, up and south. Positions and attitudes stay in double precision until the renderer subtracts the camera position. An object a few centimeters across can then occupy the foreground while the Earth is thousands of kilometers away. The depth buffer uses reverse depth for the main view.

* [Powered ascent](../tools/fit_ascent.py) fits continuous acceleration by weighted least squares to the range, height and inertial velocity observations. Each segment is integrated analytically and stored in a [Hermite table](../engine/boost.inc). The clock evaluates position and the derivative of the same curve. Between observations the trajectory is a reconstruction. Pitch and roll are fitted separately.
* [Parking orbit and translunar coast](../engine/orbit.hpp) use conic propagation. The injection burn joins the coast arcs continuously in position and velocity. At insertion the reference inertial speed is about 7,793 m/s. It reaches about 10,834 m/s after injection. The player’s velocity readout is relative to the rotating Earth. Its acceleration in g is proper acceleration, so a freely coasting spacecraft reads near zero.
* [Detached hardware](../engine/bodies.hpp) starts with the position and motion of the parent stack. Separation impulses act over finite times. The solver integrates translation in an inertial frame with central gravity and atmospheric drag. Each free body has its own spin. The adapter panels initially rotate about hinges, then depart with the tangential speed of the panel and spring impulse.
* [Rendezvous](../engine/rendezvous.hpp) works in a frame held against the stars. It includes relative thrust, differential gravity and a compliant capture. The reported contact speed, four-inch offset and probe stroke constrain the docking. The direction of the offset, stiffness and fine alignment are modeled. See sections 4 and 8 of the [mission report](https://www.nasa.gov/wp-content/uploads/static/history/alsj/a11/A11_MissionReport.pdf).
* **Ocean views** use an effective drag model fitted to the report’s predicted first- and second-stage impacts. The first stage reaches the sea near 543.7 s and the second near 1,213.7 s. The model keeps each stage intact and continues briefly into the water. Breakup, exact impact attitude and spray are especially uncertain.

The major events are deterministic functions of mission time. The solver can sample loaded trajectories or recompute seeded particle histories in either direction. An exact repeat assumes the same camera, settings, frame size, browser and graphics device. Floating-point operations, texture filtering and font rasterization can differ between devices. On a moving camera, the paused exposure starts again when the view settles. In a tall viewport, close orbital shots widen their lens to keep the same camera position relative to the spacecraft. This preserves the sightline between Columbia and Eagle.

## The moving air

The bright core, the dirty gas recirculating at the base of the vehicle, and the cloud racing across the ground move on very different time and length scales. They use separate solvers and meet as light and extinction along the camera ray.

| Part of the image | How it is produced |
| --- | --- |
| Cold vapor | [A time-dependent volume](../tools/flow/vent.cpp) carries material away from the vents before liftoff. Lighting and viewing direction are applied when the camera renders. |
| Engine start | [A local 256 × 160 × 256 grid](../tools/flow/start.cpp) advances the exterior recirculating gas at 320 steps per second. It supplies 32 recorded states per second for the 2.5-second startup interval. [Spatial moments](../engine/ignition.hpp) put the transient light back onto the surrounding metal. |
| Steam, spray and combustion products | [The moving pad grid](../tools/flow/pad.cpp) covers 320 × 180 × 488 cells. It applies advection, confinement, pressure projection, buoyancy, changing volume and the transfer of momentum to entrained air and liquid. Solid geometry turns the flow out of the trench. Integration runs from 84 down to 42 steps per second as the domain grows. |
| Movement between stored states | The renderer locates the two adjacent times and moves samples through the recorded velocity fields toward both. A divergence-free fine-scale field adds smaller eddies. [Volume lighting](../engine/steam_light.hpp) carries the contributions of sunlight and hot products separately. |
| Exhaust above the trench | [The mean jet](../tools/flow/jet.cpp) uses a compressible, axisymmetric finite-volume solver. [A turbulent shear layer](../tools/flow/shear.cpp) and [a separate annular flow](../tools/flow/shroud.cpp) break up the boundary. [The live model](../engine/gas.hpp) follows five stream tubes, their individual throttle histories and the travel time of gas down the plume. |
| High altitude | Falling ambient pressure changes the expansion and the interaction of neighbouring streams. [The aerosol model](../engine/aerosol.hpp) follows the wider fan of cooling particles, with drag, slip and diffusion. The change from incandescent gas to sunlit material and the reverse flow around the base are reconstructed visually. |
| Mach 1 | [A different compressible calculation](../tools/flow/sonic.cpp) follows air passing the outer shape of the vehicle. The density gradient bends light, while the cooling and humidity govern the water droplets. They can appear in multiple layers, break up and evaporate. |
| Staging | [An inertial grain model](../engine/staging_cloud.hpp) samples the opposed plumes at 256 Hz, then deposits hot and cool fractions in a moving volume. The two stages continue moving separately inside the cloud. |

The [Cape Kennedy sounding](../engine/sounding.hpp) supplies pressure, temperature, wind and humidity. Its source is the nominal 14:00 UTC profile at station USM00074794 in the [NOAA Integrated Global Radiosonde Archive](https://www.ncei.noaa.gov/products/weather-balloon/integrated-global-radiosonde-archive). The balloon and the rocket followed different paths. Small-scale moist layers, ice shedding, turbulence and combustion color are reconstructions. The luminous exhaust is an optical model of external flow. It omits detailed chemical kinetics and internal engine processes.

[Flight observations from earlier Saturn V launches](https://ntrs.nasa.gov/api/citations/20160013592/downloads/20160013592.pdf#page=64) describe some gas returning between the F-1 jets toward the base heat shield. In the [exhaust model](../shaders/medium.frag.glsl), falling ambient pressure initiates this flow. The pockets between the engines remain faint as the plume expands. Their size and brightness are estimates. The brief flare around center-engine cutoff is a separate transient.

At maximum dynamic pressure the press-site camera looks almost straight down the plume. The renderer samples the gas on planes perpendicular to the engine axis so adjacent rays cross the same layers. It packs more planes near the nozzles. The [heat shimmer calculation](../shaders/compose.frag.glsl) uses a finite footprint in the gas and estimates how far the light travels between emission and refraction. For a distant view, the effective separation is about 36 m. This limits apparent displacement under extreme magnification.

The east-camera view is based on [NARA 255-FR-7765](https://unwritten-record.blogs.archives.gov/2024/07/16/spotlight-apollo-11-launch-footage-july-16-1969/). In the player, atmospheric disturbances can obscure the edge of the cloud. The [image-based front test](../tests/smoke-front.cjs) measures its apparent lateral expansion relative to a locked view at T−2.5 seconds. The table gives the distance of each visible front from the center of the picture, projected onto the plane of the rocket. The scale assumes an observer 914.4 m away.

| Mission time | Screen left | Screen right |
| ---: | ---: | ---: |
| T−2 s | 109 m | 107 m |
| T−1 s | 178 m | 164 m |
| T+0 s | 230 m | 221 m |
| T+1 s | 270 m | 263 m |
| T+2 s | 303 m | 295 m |

In a test of the standard player at 24 fps, the median expansion rates were 55 m/s on the left and 52 m/s on the right. The test used quarter-second differences once the fronts passed 60 m and stopped measuring speed at T+0.5. These are apparent speeds in the simulated images. The plume itself moves much faster. The brightness threshold, sunlight, perspective and haze can all affect where the visible edge appears.

Early Saturn flight observations also informed the high-altitude color change and interactions near center engine shutdown. See [Saturn V flight environments, section 4](https://ntrs.nasa.gov/api/citations/20160013592/downloads/20160013592.pdf#page=64).

### Why the steam has depth

The [decoder](../engine/deflector.hpp) filters the concentration across the smallest resolved cells before it computes light transport. The velocity, heat and fuel fields keep their original resolution. The fourth channel of the [turbulence volume](../tools/flow/eddy.cpp) stores a smooth union of overlapping lobes. The [volume shader](../shaders/medium.frag.glsl) uses the local flow to carry several scales of that pattern through the broad cloud. The extra detail represents mixing below the grid scale.

At a point inside the cloud, the shader traces a short ray toward the sun. It accumulates optical depth in the folds that face the light and uses the C++ light field for the rest of the ray. A separate depth lookup accounts for the tower and rocket. Sky light and scattered sunlight still reach the shaded side. Close to the engine deck, the higher settings also trace toward the fire and adjust its local visibility relative to the coarser grid. The same moving volume attenuates light on the pad and terrain.

The [lighting check](../tests/steam-light.cjs) holds the time and camera fixed in each comparison. One pair changes the sunlight reaching the steam. A second pair hides the steam from the camera while keeping its shadow on the land, then switches that shadow off. The test repeats the overhead comparison at a different time and returns to the lagoon camera to check replay.

## Lagoon and Atlantic

Use the low camera across the lagoon to see the reflection break up at liftoff. Follow the first stage to T+543 s for a close view of the Atlantic. In each view the [wave model](../engine/ocean.hpp) evaluates the same wavelengths at the same mission time, including on a backward seek. It combines four bands of offshore waves and three bands of short waves in shallow water. The lagoon model assumes a southerly breeze and a representative depth of 1.68 m. The [coastal survey](../assets/README.md) gives the shape of the banks. Water depth, suspended sediment, wind shelter and sandbars are estimates.

At low angles the [reflection pass](../shaders/compose.frag.glsl) looks for the first crest along the camera ray, so a nearer wave can cover a bright reflection behind it. From higher up, the [surface shader](../shaders/sky.frag.glsl) uses the variance of slopes too small to see to spread sunlight over the water. That transition draws on [Bruneton, Neyret and Holzschuch](https://anato-data.inrialpes.fr/Publications/2010/BNH10/article.pdf) and the discussion of wind and sun glitter in [JPL's sunglint report](https://hyspiri.jpl.nasa.gov/downloads/2011_Sunglint_Report/2011_HyspIRI_Sunglint_Report_11-4.pdf#page=17). The sky reflected in the water includes the moving cloud field. Light returning from the bottom takes a longer path at oblique angles and loses color according to the estimated water depth.

At impact, the [surface displacement](../shaders/waves.glsl), [spray](../engine/atmospherics.hpp) and foam use the same entry time and position. Droplets have stable launch times and velocities even when playback jumps into the middle of the splash. The renderer traces reflections of the stage against visible surfaces in the picture. Parts outside the frame can be missing in the reflection. The splash is a reconstruction with a moving wave front and ballistic spray. It does not model the structural failure of the tanks underwater.

## Launch site roads and vegetation

The [road builder](../engine/pavement.hpp) cuts the flat pavement at intersections before generating triangles. The wider road continues across the junction and the other strips stop at its edges. This gives each point a single visible surface. The [geometry test](../tests/geometry.cpp) checks the projected triangle interiors and the combined road area after conversion to the coordinates used by the GPU.

[The landscape generator](../engine/habitat.hpp) estimates the density of the understory from patches of the aerial survey. It places small clumps on dry land and builds branching groups of leaf surfaces around taller trunks. Wind bends the crowns. Projecting their lobes at the launch sun angle gives a shadow even outside the launcher's detailed shadow map. One channel of the ground map holds both the shadow and the worn shoulders of the access roads on opposite sides of a neutral value. The distant vegetation shadows stay at their launch orientation.

Close to a [ground camera](../tests/habitat.cjs), the [surface shader](../shaders/sky.frag.glsl) samples the grass at increasing depths along the sightline. A head-on view shows the sunlit tips and the soil between them. A low camera sees overlapping tufts leaning in the same gusts as the lagoon. Farther out, bands of mowing, differences in drainage and patches of exposed sand take over. The grass color comes from a [generated texture](../assets/README.md#vegetation). The solver does not track individual grass blades or scorch marks.

## Light, lens and landscape

The [vehicle](../engine/vehicle.hpp), [pad](../engine/complex.hpp), [gantry](../engine/gantry.hpp), [Columbia](../engine/columbia.hpp) and [Eagle](../engine/eagle.hpp) are built from geometry. Small piping, corrugations, panel edges, latticework and the folded blankets on the lunar module react to the active lighting. The [reference list](../assets/README.md) includes photographs and structural plates. Fine materials and hidden hardware involve interpretation.

Sunlight uses shadow maps at two scales. On the pad, [a radiosity solve](../engine/radiosity.hpp) transfers diffuse light between patches of concrete, vehicle and tower. Directional probes store the incoming illumination. Emitting regions in the gas supply additional changing illumination. The materials use a [microfacet reflection model](../shaders/object.frag.glsl). The most detailed orbital views can trace reflections through a [hierarchy of the spacecraft triangles](../engine/mirror.hpp). Some layers, including transparent exhaust and loose fragments, are omitted from reflections.

[Atmospheric transport](../tools/atmosphere.cpp) integrates seven scattering orders in a spherical atmosphere and keeps the direct sunlight separate. [Local clouds](../engine/clouds.hpp) are evaluated as volumes. Farther out, the orbital cloud bands are built from an [ERA5 reconstruction](../tools/weather.py). Solar and lunar positions use JPL Horizons tables. The stars come from the Yale Bright Star Catalogue. Daylight exposure leaves most of the stars too dim to see. The coastline uses contemporary orthophotography with an authored 1969 launch complex. Roads, shorelines, vegetation and city lights outside the immediate pad can differ from the historical landscape.

The renderer records linear light into floating-point targets on supported hardware. [Metering](../shaders/meter.frag.glsl) and the [film response](../shaders/post.frag.glsl) map the radiance to a display image. The film integrates aperture and shutter samples before this step. The regular print uses **SDR Rec. 709**. The internal high dynamic range preserves bright exhaust and variations in shadow during rendering.

In the interactive camera, **Freeze** holds the time of all rays fixed. A timed exposure integrates the evolving scene on either side of the displayed mission clock. The [automatic shutter](../web/06-lens.js) in Cinema checks the motion of the actual vehicle meshes, matches ice crystals by particle ID and measures image motion during a nominal 1/48 second exposure. Rapid movement shortens that exposure. The **Aperture** setting changes the cone of rays through the focus plane. The meter compensates for changes in shutter and aperture to keep the brightness consistent. The central focus distance comes from the depth buffer. A very close object can exceed the resolving power of the finite set of lens samples.

The [HDR print](../tools/film/hdr/print.glsl) reads the floating-point result after shutter integration, metering and lens scatter. It retains the color and toe of the film curve in the shadows. In the highlights, a second response to scene exposure maps excess energy toward a 1,000 cd/m² ceiling. The virtual target uses D65 and a reference white near 203 cd/m², following [ITU-R BT.2408](https://www.itu.int/dms_pub/itu-r/opb/rep/R-REP-BT.2408-8-2024-PDF-E.pdf#page=8). The renderer converts the scene’s BT.709 primaries to BT.2020 in linear light and applies the [BT.2100 PQ response](https://www.itu.int/dms_pubrec/itu-r/rec/bt/R-REC-BT.2100-3-202502-I%21%21PDF-E.pdf#page=6). Its colors originate within the smaller gamut.

The [plate writer](../tools/film/hdr/plates.cpp) packs 11, 11 and 10 bits for red, green and blue over this luminance interval. The last bits travel in the fourth component of an offscreen texture. The writer measures the brightest channel per pixel in linear light and averages those maxima per frame, as described in [SMPTE’s HDR metadata report](https://www.smpte.org/hubfs/er0997-2015.pdf?hsLang=en#page=45). The HEVC file carries the maxima over the actual film. The display and the room affect how those values appear.

## Sound and time

Turn off **NASA countdown** in **Settings** to isolate the exterior. Listen at **Service road**, then replay at **Press site**. In the [listener test](../tests/pressure.cjs), the direct engine signal first crosses a low threshold at T−2.8 s and T+13.5 s respectively. The difference comes from sound travel time. Zooming the lens leaves the microphone where it was.

The five [F-1 pressure histories](../engine/flight.hpp) drive the light-up transients. [C++ synthesis](../engine/acoustics.hpp) combines five independently fluctuating low-frequency jet cores with bursts of faster mixing noise. Compressions travel faster than rarefactions. A one-dimensional Burgers equation evolves a periodic pressure waveform into sharp fronts. The solver integrates the waveform, finds a lower envelope of parabolas and differences the result over each sample. A path close to the source and a more developed path feed the same [Web Audio graph](../web/04-sound.js).

[Apollo sound measurements](https://physics.byu.edu/docs/publication/8748#page=5) informed the low-frequency spectrum. The [crackle study](https://physics.byu.edu/docs/publication/2120) motivates testing how sharply pressure rises. In this model the skewness of successive sample differences grows from 2.32 to 8.67 at 24 kHz. Those are [regression measurements](../tests/acoustics.cpp) on the synthetic waveforms. Absolute levels, spectral balance for small speakers, absorption and limiting are mixing choices.

The [listener](../engine/engine.cpp) follows the direct path, both exits of the flame trench, a moving source behind the nozzles and a ground reflection. The principal sources reach two virtual microphones 18 cm apart. The camera starts vibrating as the pressure reaches it. The source records repeat after 16 seconds, with different travel times and playback speeds on the individual paths.

At a fixed supersonic flyby, the bow and tail produce an N-shaped pressure pulse. The [pass solver](../engine/pass_sound.hpp) uses local velocity, wind and sound speed. Inside the cone, waves from two different emission times can arrive together. The older branch runs through the pressure history in reverse. For a test station at T+80 s, the bow arrives at about T+80.16 s, the engine plane follows about a quarter second later and the free jet comes last. Rates and amplitudes are bounded near the cone. The straight-line model fades out as the vehicle gets farther from the station.

In live play the NASA countdown runs at normal forward speed. In the film, the voices come from [fourteen edited NASA excerpts](../assets/film/radio/playlist.json). Their placement follows the edit, so the first syllable of a call can precede or follow its original clock time. The [mix](../tools/film/mix.py) keeps the close microphone under the cut to the east camera until the roar reaches the remote station. The sounds of the small mechanical releases are synthesized. The exterior falls silent in orbit.

## Why a jump can briefly pause

The packaged players hold compressed recordings locally. The phone site loads the required intervals on demand. Independent gzip blocks end on solver record boundaries. The two sides of an interpolation interval can live in different blocks. Before advancing the clock, the site checks for both. It suspends the audio while waiting and resets the playback time reference on resumption. It also releases the large flow textures outside their periods of use.

Global cloud layers arrive in pairs of low and high maps for 14, 16 and 18 UTC. Only the first pair and one wind map are needed during countdown. The later pairs load before the weather shader blends them into view. The phone player also uses lossless byte differences to compress atmospheric scattering, surface detail and turbulence. [The data checks](../tests/site-blocks.cjs) exercise 5,569 time changes and compare the original arrays with their delivered values.

Touch devices keep the full scene in Wasm. The [mobile geometry loader](../web/02-geometry.js) uploads the meshes needed for each view, including objects that only cast shadows. Each upload copies its range of vertex data byte for byte and changes the index origin. An extra 6 MiB of older geometry stays available to avoid repeated transfers during small camera movements. For the 2,880 film viewpoints in a 390 × 844 layout, requests for vertex and index storage averaged 23.7 MB and peaked at 61.4 MB. The complete geometry requires 83.6 MB. These measurements exclude textures, render targets and driver overhead.

The standard player and site preserve a 160 × 90 × 244 representation of the launch cloud. The Cinema file and film retain the full 320 × 180 × 488 density grid. Choosing Cinema in Settings controls rendering quality within the file that is open. For the highest pad resolution, open the larger file first.

## Phone playback

At startup the engine computes the initial ice fractures, water outlets and the sine and cosine of each angular mode in the exhaust. During the flight, angle addition combines these fixed values with each wave’s phase at emission. The [water model](../engine/deluge.hpp) keeps 512 releases per outlet, enough for the maximum spray lifetime at every quality level. Each entry records the release index and rate. Gravity, wind, plume motion and the viewing direction are evaluated for the requested time.

While the clock runs or the camera moves, the renderer measures how much of the picture each part of the plume occupies. A long lens can resolve distant smoke, so distance alone cannot select the sampling rate. Broad, distant sections use a half-width, half-height buffer and keep their optical depth, wind and self-shadowing. A [depth check](../shaders/wake-resolve.frag.glsl) at full resolution keeps smoke behind the rocket and tower. Thin trails, close exhaust and intervening effects retain their usual sampling. Pausing and releasing the camera restores the full integration budget. Cinema and film exposures bypass these shortcuts.

The renderer borrows two bloom textures to integrate distant weather during ascent. Surface shading, the coastline and the atmosphere remain at the current picture resolution. Above 44 km the weather also returns to that resolution to keep the bright horizon sharp. The launch complex uses a compact index list when individual hardware facets project to less than a hundredth of a pixel in area.

Each [shadow map](../engine/renderer.hpp) has its own list of objects in light space. The renderer reuses the map when its projection, light direction, mesh ranges and transforms are identical. A turn at a fixed mission time can also reuse the exhaust solution. The C++ engine updates the plume coordinates relative to the camera from the original double-precision positions.

The site divides work across three parts of the browser.

* The C++ engine supplies the camera, flight dynamics and parcel histories for the current mission time.
* The ignition sequence stores the results of both lighting sweeps and the four reflection sources with each of its 81 records. The [site builder](../tools/site/ignition.cjs) uses the original Wasm solver to calculate them. At liftoff a [Web Worker](../tools/site/lookahead.js) prepares up to two upcoming steam records in the direction of playback. It runs the same C++ decoding and lighting code as the main thread. A result is only eligible for its own timestamp. After a seek, the main thread can compute any missing record itself.
* WebGL 2 handles shadows, lighting, the atmosphere, optical effects and volume integration. During adaptive motion from T+88 through T+164 s the [GPU parcel solver](../tools/site/parcel.js) also deposits the expanding first-stage exhaust. It samples 1,024 stratified parcels in each population per engine and station, accumulates their contributions in floating point, spreads the result along two axes, then transfers all 48 slices into a 3D texture on the GPU. The ray marcher samples that field directly. Pausing in Adaptive, selecting High or Cinema, or using a device without the required GPU support restores the C++ solution with 4,096 samples and 96 slices.

For the [separation cloud](../tools/site/parcel-stage.js) at T+162.1 to T+166.91 seconds, the engine calculates the moving source of each emission in double precision. During Adaptive motion the GPU integrates all 304 grains from each source and deposits scattered light and residual heat into neighboring depth slices. A single point covers both layers. The reconstruction pass filters the field along three axes and packs it into a 76 × 76 × 102 texture for the next light transport pass. A paused Adaptive view goes back to the C++ solver even if mission time is unchanged. Both solvers use the same grid, seeds and 256 Hz emission clock.

The [wave renderer](../tools/site/parcel-wave.js) uploads the C++ wave modes once. During Adaptive motion it advances the phases from mission time. The [Stockham transform](../tools/site/parcel-wave.frag.glsl) takes seven passes along each direction to turn the 128 × 128 spectra into wave heights, slopes and curvature. Its last pass writes to the texture array shared by the water and reflection shaders. It skips the shallow bands outside the Cape and the entire calculation above the horizon. Devices that cannot run the GPU passes use the C++ transform.

The [frame scheduler](../web/06-phone.js) checks a GPU completion signal without blocking input. If the last frame is still running, it skips the current opportunity to draw and uses the elapsed time on the next update. It lowers the resolution after repeated overruns and requires sustained spare time before increasing it. The playback targets are 30 frames per second normally and 20 with Low power. When a paused exposure is complete, the player suspends its animation loop until there is a change.
