# Space Battle

An offline path tracer in C++20 and Vulkan ray queries, and the 55-second space battle it renders. Models, materials, explosions, choreography and camera moves are all generated in code. There are no art assets and no game or physics engine.

![The hero ship flies past the planet into the battle, a burning wreck shoots by, and the camera swings alongside as a cruiser burns](docs/dogfight.gif)

| | |
|---|---|
| ![The hero ship banks past smoke and enemy fighters](docs/hero.jpg) | ![A cruiser blows apart in front of the planet's edge](docs/cruiser.jpg) |
| ![Twin guns on a cruiser's hull fire red lasers](docs/guns.jpg) | ![The hero ship flies down the mothership's trench under fire](docs/trench.jpg) |
| ![The battle seen over the pilot's shoulder, through the canopy](docs/cockpit.jpg) | ![The pilot, with the cockpit reflected in the visor](docs/pilot.jpg) |

**How it was made:** [Directing a Space Battle with Claude Opus 5.6](https://ezjones.github.io/posts/directing-a-space-battle/)

Written with Claude Opus 5.6 in [Claude Code](https://claude.com/claude-code). The rendering core started in [Cab 9 Chase](https://github.com/ezjones/cab-9-chase).

**Contents:** [At a glance](#at-a-glance) · [One frame](#one-frame) · [Path tracer](#path-tracer) · [Motion blur](#motion-blur) · [Materials](#materials) · [Explosions](#explosions) · [Finishing](#finishing) · [Scene and time](#scene-and-time) · [Performance](#performance-and-memory) · [Build](#build) · [Usage](#usage) · [Code map](#code-map) · [Limits](#limits-and-shortcuts)

## At a glance

| | |
|---|---|
| Output | 1,324 frames, 24 fps, 1080p by default; H.264, or 16-bit PNG and 10-bit ProRes 4444 |
| Sampling | 64 paths per pixel, each at its own moment in the shutter; up to 3 bounces |
| Geometry | 61 procedural meshes, 3.68 M triangles; up to 6,001 instances in a frame |
| Lights | up to 44 large lights, plus up to 587 local ones in a 64³ grid |
| Volumes | up to 80 ray-marched fireballs in a frame, from 3 simulations of 128³ cells × 40 steps |
| Battle | 640 simulated dogfighters, 136 of them destroyed; 458 more in swarms; 17,606 shots in all |
| Code | about 3,000 (long) lines of C++ and GLSL |

## One frame

```mermaid
flowchart LR
    A[Film time to script time] --> B[Gather instances, lights, fireballs]
    B --> C[64 slices: rebuild TLAS, trace 1 path per pixel]
    C --> D[Denoise on CPU]
    D --> E[Stars, sparks, lamps]
    E --> F[Lens, film and color]
    F --> G[PNG]
```

The scene is a pure function of time, so any frame can be rendered alone and in any order. Random numbers are seeded from the pixel, frame and slice.

The CPU finishes frame *n* while the GPU traces frame *n+1*. Finished frames are written to a `.part` file and then renamed, so an interrupted run never leaves half a frame behind.

## Path tracer

Everything is traced in one compute shader, [`shaders/pathtrace.comp`](shaders/pathtrace.comp), with `VK_KHR_ray_query`. There is no ray tracing pipeline and no shader binding table.

- **Acceleration structures:** one BLAS per mesh, built once. The TLAS is rebuilt for every slice of every frame.
- **Coordinates:** each frame is stored relative to the hero's position, which keeps 32-bit floats precise across a battlefield several kilometers long.
- **BRDF:** GGX with visible-normal sampling, Schlick Fresnel, a Lambert base and an optional clearcoat with its own normal and roughness. One lobe is picked per bounce, and Russian roulette starts after the second.
- **Direct light:** candidates are drawn in strata from two lists, the large lights (fireballs, reactor) and the local lights (lasers, engines, lamps) in the hit point's 40 m grid cell. Each is weighted by its unshadowed contribution, one is kept, and only that one gets a shadow ray. The first hit considers up to 12 candidates per list, later hits up to 5.
- **Glossy surfaces:** lobes with roughness below 0.25 skip light sampling and find lights by being traced. That's how lasers and explosions show up as reflections in hulls and in the visor.
- **Sun:** a small disc sampled with its own shadow ray, dimmed by smoke at the first hit.
- **Camera:** thin lens with a tall oval aperture, so depth of field is traced and highlights stretch as they do in anamorphic glass.

Instance masks separate what each kind of ray can see:

| Mask | Contents | Seen by |
|---|---|---|
| 1 | The world | All rays |
| 2 | The hero ship | Its own camera ray, plus bounce and shadow rays |
| 4 | Glowing stand-ins for the swarm's lamps | Bounce and shadow rays only |
| 8 | Canopy glass | A dedicated query that adds reflection, tint and haze |

## Motion blur

The shutter is open for half a frame. It is split into as many slices as there are samples per pixel. For each slice, the CPU evaluates every transform at that instant, the GPU rebuilds the TLAS, and one path per pixel is traced.

Blur therefore appears correctly in reflections, shadows and curved motion, with no velocity buffer. Two details matter:

- **The camera moves within a slice.** World rays use a random time inside the slice, which hides the steps between slices.
- **The hero uses the slice's midpoint camera.** The ship moves with the camera, so this keeps it sharp while the background streaks.

Fireballs, lights and engine plumes also move within the frame, by their velocity.

## Materials

[`shaders/materials.glsl`](shaders/materials.glsl) holds 26 procedural materials and no image textures. Patterns are computed in object space, in meters, from one tileable 128³ noise texture and integer hashes.

- **Hull plating** splits square cells recursively into rectangles. Each panel gets its own shade, roughness and slight tilt, at up to three scales.
- **Wear** combines noise with edge values stored in the mesh: bare metal on rims, grime along seams, soot streaks, and heat tint near the engines.
- **Filtering:** seams and windows are widened and faded using the pixel's footprint at that distance, so small detail doesn't flicker far away.

The planet is evaluated analytically in the sky function in [`shaders/space.glsl`](shaders/space.glsl): terrain, clouds, city lights on three lattices, lightning and an atmosphere shell. It has no geometry.

## Explosions

### Simulation

[`src/pyro.cpp`](src/pyro.cpp) is a combustion solver that runs once on the CPU.

1. Fuel burns into heat and soot, and adds divergence, which is what makes the gas expand.
2. Flame-driven turbulence and vorticity confinement keep the curls sharp.
3. A pressure solve (22 red-black SOR iterations) makes the velocity field match that divergence.
4. Clamped MacCormack advection moves temperature, fuel, soot and velocity.

It produces 3 variants of 40 steps, packed more densely toward the start, where things change fastest. Each is an RGBA8 3D texture holding density, temperature, baked sunlight and diffused fire glow. The result is cached in `pyro.bin` (1 GB).

The sunlight is baked along the volume's +Y axis, so every fireball is placed with +Y facing the sun and only spun around that axis. That gives variety without invalidating the lighting.

### Rendering

- **Camera rays** take 6 to 68 jittered steps through each fireball. The simulated cloud is pushed out into rounded lobes at three sizes, with creases between them where the fire shows. Every sample is shadowed by its neighboring lobes and lit by the sun and by the strongest fire nearby.
- **Glossy bounce rays** take 9 steps through the plain simulation, so reflections show fire and smoke. Diffuse bounces skip the volumes.
- **Smoke by depth:** the tracer records how much of each camera ray the smoke absorbs in 12 logarithmic distance slices. Sparks and lamps drawn later use this to sit behind smoke correctly.

The final reactor blast isn't simulated. It is an analytic sphere with a noisy corona and a ray-marched shock ring.

## Finishing

[`src/post.cpp`](src/post.cpp) runs on the CPU:

1. **Denoise** with Open Image Denoise in HDR, guided by albedo and normals.
2. **Draw small lights** that a denoiser would smear: stars, sparks, distant engines and the swarm's lamps. They are streaked over the shutter, depth tested and blurred to match the lens.
3. **Lens:** bloom from an image pyramid, horizontal streaks, ghosts, dirt, barrel distortion and chromatic aberration.
4. **Film:** red halation, exposure that recovers after a flash, and gate weave.
5. **Color:** ACES tone mapping (Stephen Hill's fit), sRGB, then film grain.

Glow sizes scale with resolution, so they cover the same share of the picture in 1080p and 4K.

## Scene and time

[`src/battle.cpp`](src/battle.cpp) starts with tables of keys: flight path, dodges, rolls, gun bursts, camera offsets, zooms and film speed. The scene is baked from them in about 2 seconds.

- **Two clocks:** the choreography lasts 41.9 s of *script time*. A speed curve stretches it to 55.2 s of *film time*, which is how slow motion works. Shutter length follows the curve.
- **Flight:** Hermite keys are smoothed and sampled at 120 Hz. The hull's attitude then follows on a damped spring, so the ship leans late and settles, which gives it weight.
- **Camera:** it has a target position relative to the hero and chases it on its own spring. A second spring aims it, to hold the hero at a chosen place in the picture.
- **Shake:** blasts, hits and near misses push the camera by size and distance, from the same event lists that draw them.
- **Dogfight:** 640 fighters pick targets, lead their shots and avoid hulls at 30 steps per second. The run is recorded and played back.
- **Clear lens:** shots and small ships that would pass through the camera are moved or removed.

### Master and cutaways

The master is one unbroken camera. [`src/edit.cpp`](src/edit.cpp) lays 15 cutaways over it, covering 638 of the 1,324 frames, on fixed 24, 35 and 50 mm lenses. Each entry is a frame range, a lens, start and end positions, and a mount:

| Mount | Camera is attached to |
|---|---|
| `COCKPIT` | The pilot's head position, inside the ship |
| `RIG` | The hero's flight path |
| `ORBIT` | A circle around a fixed point |
| `PAN` | A fixed place, turning between two directions |
| `BATTERY` | A big gun's platform |
| `WORLD` | Fixed coordinates (available, not used in this edit) |

A cutaway shows the same instant the master would, so all versions share one timeline and can be cut together freely.

## Performance and memory

Measured on an AMD Radeon 8060S (Ryzen AI Max+ 395), the only machine this has been tested on, at 1920×1080 with 64 samples:

| | |
|---|---|
| Average frame | about 2 to 3 s; simple frames take under 1 s |
| CPU finishing | 0.3 to 0.5 s, overlapped with the next frame |
| Whole film | roughly 40 to 70 minutes, depending on the view |
| Start-up | 3 to 9 s, once `pyro.bin` exists |

These runs shared the graphics card with other work, so they include some waiting.

Graphics memory comes to about 2.1 GB at these settings, added up from buffer sizes: 1.0 GB of explosion textures, 0.6 GB of acceleration structures, 0.2 GB of geometry, 0.2 GB of frame buffers and some smaller buffers. Reading frames back takes another 0.2 GB.

Slices are submitted one at a time. Queuing several while another renderer used the same card caused a driver timeout.

## Build

The shader is compiled in WSL, and the program is built and run as a native Windows executable.

| Where | What |
|---|---|
| Windows | A GPU and driver with Vulkan 1.2, `VK_KHR_ray_query` and `VK_KHR_acceleration_structure` |
| Windows | CMake 3.26 or later, Ninja, Clang and FFmpeg, all on the `PATH` |
| WSL | `g++`, `rsync` and the `libshaderc` development package |
| This folder | The [Open Image Denoise](https://github.com/RenderKit/oidn/releases) 2.x Windows release, unpacked into `third_party/oidn` before the first build (tested with 2.5.1) |

```bash
./build.sh
```

This compiles the shader to a SPIR-V header, copies the sources to `C:\Users\<you>\space-battle` and builds there. It assumes your WSL and Windows user names match. If they don't, set `SPACE_DEST` to another folder under `/mnt/c`.

## Usage

Run it from the folder it was built in:

```bash
cd /mnt/c/Users/$USER/space-battle

./build/space_battle.exe                                                   # the version with cutaways, 1080p
./build/space_battle.exe --master --out master                             # the single unbroken camera
./build/space_battle.exe --take shoulder --out shoulder                    # the whole film from the cockpit
./build/space_battle.exe --still 26.5                                      # one picture, at 26.5 s of film time
./build/space_battle.exe --preview                                         # quick grey animation with frame numbers
./build/space_battle.exe --size 3840x2160 --spp 128 --prores --out film4k  # 4K, 16-bit frames, ProRes 4444
```

The first run simulates the explosions, which takes about a minute.

| Option | Default | Meaning |
|---|---|---|
| `--size WxH` | `1920x1080` | Resolution |
| `--spp N` | `64` | Samples per pixel, and time slices in the shutter |
| `--shutter F` | `0.5` | Part of the frame the shutter is open |
| `--exposure E` | `1` | Brightness |
| `--frames A-B`, `--step N` | all, `1` | Render part of the film, or every Nth frame |
| `--still T` | | One picture at film time T; can be repeated |
| `--master` | off | Leave out the cutaways |
| `--take shoulder\|pilot` | | Full-length cockpit view |
| `--reuse DIR` | | Link frames that match an already rendered master instead of rendering them again |
| `--prores` | off | 16-bit PNG frames and a 10-bit ProRes 4444 file |
| `--preview`, `--label` | off | Grey preview; frame numbers on color renders |
| `--check` | | Report clearances, framing and motion limits without using the GPU |
| `--validate` | off | Turn on the Vulkan validation layer |
| `--out DIR` | `render` | Output folder |

`--help` lists the rest.

**Output:** frames go to `<out>/frames`, and the film is encoded when all of them exist.

**Resuming:** run the same command again to continue, because finished frames are skipped. After changing the scene, use a new `--out` folder.

**All four films:** `tools/render_final.sh` renders master, edit, shoulder and pilot one after another as ProRes. It defaults to 4K with 128 samples; set `SIZE`, `SPP` and `OUT` to change that. It pauses while another program is using the graphics card. It always works in `C:\Users\<you>\space-battle`, whatever `SPACE_DEST` says.

> [!WARNING]
> Leave `--gpu-denoise` off. It makes the denoiser share the GPU with the renderer, which very likely crashed the AMD driver on an earlier project.

## Code map

| File | Contents |
|---|---|
| `src/main.cpp` | Options, frame loop, preview window, PNG and video output |
| `src/gpu.cpp` | Vulkan setup, acceleration structures, slices, readback |
| `src/scene.cpp` | Per-frame instances, lights, light grid, fireballs, plumes and sparks |
| `src/battle.cpp` | Choreography, dogfight simulation, master camera and shake |
| `src/edit.cpp` | Cutaways, swarm launch and big guns |
| `src/ships.cpp`, `src/cockpit.cpp`, `src/mesh.cpp` | Procedural models and mesh tools |
| `src/pyro.cpp` | Explosion solver and noise texture |
| `src/post.cpp` | Denoising, lens, film and color |
| `shaders/pathtrace.comp` | Path tracer |
| `shaders/space.glsl` | Planet, sky, fireballs, exhaust and reactor blast |
| `shaders/materials.glsl` | Procedural materials |

To change the battle, edit a table in `battle.cpp` or `edit.cpp`, run `./build.sh`, then `--check --no-window` and `--preview` before a color render. Delete `pyro.bin` after changing `src/pyro.cpp`.

## Limits and shortcuts

This renders one film. It isn't a general-purpose or physically strict renderer.

- **It is biased.** Bright samples are clamped to limit noise, and paths end after 3 bounces.
- **Some lights are cheats.** Soft lamps that only reflections can see give the metal something to mirror, and small lights travel with the hero. The sun also moves for the cruiser gun shot.
- **Lasers only blur along their own length.** The sideways smear from the camera's movement is removed.
- **Smoke casts shadows from the sun only.** Other lights shine through it.
- **Diffuse bounces don't see fire directly.** Explosions light surfaces through light sampling instead.
- **Explosions don't react to ships.** Each one plays back a finished simulation.
- **The build is Windows only.** `gpu.cpp` can load Vulkan on Linux, but the Linux build has no denoiser and is untested.

## Third-party code

- [Open Image Denoise](https://www.openimagedenoise.org/), downloaded separately
- [stb_image_write](https://github.com/nothings/stb), included
- [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers), included

## License

[MIT](LICENSE). The third-party code above keeps its own licenses.
