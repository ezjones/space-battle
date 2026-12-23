# Space Battle

A 55-second space battle, path traced from scratch in C++ and Vulkan. One fighter crosses a fleet battle, flies into the trench of a mothership, hits its reactor and gets out as it blows up.

**Made with Claude Opus 5.6** in [Claude Code](https://claude.com/claude-code).

![The reactor goes white, a ring of light sweeps out and the mothership comes apart](https://ezjones.github.io/posts/space-battle/ending.gif)

This is an offline renderer and the film it makes: 1,324 frames at 24 fps. There are no art assets, no game engine and no physics engine. Every ship, blast, planet and camera move is generated in code. The rendering core comes from [Cab 9 Chase](https://github.com/ezjones/cab-9-chase).

| | |
|---|---|
| ![The hero ship passes a cruiser that is blowing up](https://ezjones.github.io/posts/space-battle/still-hero.jpg) | ![The hero ship dives at the mothership through a swarm of fighters](https://ezjones.github.io/posts/space-battle/still-mothership.jpg) |
| ![Twin guns on a cruiser's hull fire red lasers](https://ezjones.github.io/posts/space-battle/still-guns.jpg) | ![The pilot, with the battle reflected in the visor](https://ezjones.github.io/posts/space-battle/still-pilot.jpg) |

## The film in numbers

| | |
|---|---|
| Dogfight | 640 simulated fighters, 136 of them destroyed, 17,733 shots |
| Around the hero | 15 capital ships, 158 swarm fighters, wingmen, hunters and turrets |
| Geometry | 61 procedural models, 3.7 million triangles before instancing |
| Explosions | 3 simulated fireballs, 128³ cells and 40 steps each |
| Edit | 15 cutaways on 24, 35 and 50 mm lenses, covering almost half the film |
| Code | about 2,900 (long) lines of C++ and GLSL |
| Render time | about 2 seconds a frame in 1080p, 40 to 80 minutes for a whole film |

Times are from an AMD Radeon 8060S (Ryzen AI Max+ 395), the only machine it has been tested on.

## How it works

### One frame

1. **Pose the scene.** Everything is a function of time, so any frame can be rendered by itself, in any order.
2. **Trace it 64 times.** Each frame is split into 64 moments inside the shutter, and the scene is rebuilt for each one. That gives true motion blur on ships, lasers, fire, reflections and shadows. The camera moves within each moment too.
3. **Denoise** with Open Image Denoise, on the CPU.
4. **Finish the picture.** Stars, sparks and small lamps are drawn in, then bloom, halation, streaks, lens ghosts, grain and color.

### Light and materials

- Hardware ray queries (`VK_KHR_ray_query`) in one compute shader, [`shaders/pathtrace.comp`](shaders/pathtrace.comp).
- Every fireball, laser and engine lights the scene. Each hit picks from all the fireballs, plus the lasers and engines in its cell of a light grid, and then traces one shadow ray.
- Materials are procedural and have no textures: worn paint, bare metal, plating, soot, glass and glowing torn edges. Patterns are laid out in meters on each object.
- Two soft lamps outside the frame are only visible in reflections. Metal looks flat without something to reflect.
- Depth of field is traced, not blurred on afterwards.

### Explosions

A small combustion solver ([`src/pyro.cpp`](src/pyro.cpp)) runs once on the CPU. Fuel burns into heat, soot and expansion, with MacCormack advection and vorticity confinement to keep the curls sharp. The result is saved as animated 3D textures, about 1 GB in `pyro.bin`.

While rendering, each fireball is ray marched. For the camera, the simulated cloud is pushed out into rounded lobes at three sizes, which leaves creases between them. The smoke is thick and shades itself, and the fire shows through the creases.

The tracer also records how much of each camera ray the smoke swallows at several distances. Sparks and lamps drawn later use that to hide behind it.

### The battle

[`src/battle.cpp`](src/battle.cpp) starts with tables: the flight path, dodges, rolls, gun bursts, camera positions, zooms and slow motion. Shots, hits, blasts, wreckage, light and camera shake all come from the same event lists, so the shake always matches the explosion that caused it.

The 640 fighters around the hero are a separate dogfight simulation that is run once and recorded.

### The edit

[`src/edit.cpp`](src/edit.cpp) is a table of cutaways. Each one is a range of frames, a lens and a way to mount the camera: in the cockpit, on the flight path, orbiting a point, panning from a fixed place or on a gun platform. A cutaway shows the same instant as the master camera, so the action never jumps.

The same system makes two full-length films from inside the cockpit. All four films have the same length and timing, so they can be stacked on a timeline and cut anywhere.

![The four films playing side by side: single camera, version with cuts, over the shoulder, pilot](https://ezjones.github.io/posts/space-battle/four-films.gif)

## Requirements

It builds from WSL and runs as a native Windows program.

| Where | What |
|---|---|
| Windows | A GPU and driver with Vulkan 1.2 and `VK_KHR_ray_query` |
| Windows | CMake, Ninja, Clang and FFmpeg, all on the `PATH` |
| WSL | `g++`, `rsync` and the `libshaderc` development package |
| This folder | The [Open Image Denoise](https://github.com/RenderKit/oidn/releases) 2.x Windows release, unpacked into `third_party/oidn` |

## Build and run

From WSL:

```bash
./build.sh
cd /mnt/c/Users/$USER/space-battle

./build/space_battle.exe --still 26.5                                      # one picture, 26.5 seconds in
./build/space_battle.exe --preview                                         # quick grey animation with frame numbers
./build/space_battle.exe --size 960x540 --spp 24 --label --out draft       # color draft with frame numbers
./build/space_battle.exe                                                   # the version with cuts, in 1080p
./build/space_battle.exe --master --out master                             # the single unbroken camera
./build/space_battle.exe --take shoulder --out shoulder                    # the whole film over the pilot's shoulder (or: --take pilot)
./build/space_battle.exe --size 3840x2160 --spp 128 --prores --out film4k  # 4K, 16-bit frames, 10-bit ProRes 4444
```

`build.sh` copies the source to that Windows folder and compiles it there. It assumes your WSL and Windows user names match.

The film is saved as `render/space_battle.mp4`, with every frame as a PNG in `render/frames`. The first run also simulates the explosions, which takes about a minute. Delete `pyro.bin` after changing `src/pyro.cpp`.

**Stopping and resuming:** finished frames are kept, so running the same command again carries on where it stopped. After changing the scene, use a new `--out` folder or clear the old frames first.

**All four films:** `tools/render_final.sh` renders them one after the other as ProRes. Set `SIZE`, `SPP` and `OUT` to change the defaults, which are for 4K. It pauses while another program is using the graphics card.

`--help` lists the other options.

> [!WARNING]
> Leave `--gpu-denoise` off. It makes the denoiser share the GPU with the renderer, which very likely crashed the graphics driver on the last project.

## Changing the battle

1. Edit a table in `src/battle.cpp` or `src/edit.cpp`.
2. Run `./build.sh`, then `--check --no-window` to find near misses, framing problems and jerky motion without rendering anything.
3. Run `--preview` to judge the movement, then a color draft.
4. When it looks right, render the film.

| File | What it does |
|---|---|
| `src/battle.cpp` | Choreography: hero, escorts, swarm, mothership, finale, camera and shake |
| `src/edit.cpp` | The cutaways, the swarm launch and the big guns |
| `src/cockpit.cpp` | Cockpit, pilot and helmet |
| `src/scene.cpp` | What each frame needs: instances, lights, fireballs, plumes, sparks |
| `src/ships.cpp`, `src/mesh.cpp` | Procedural models |
| `src/pyro.cpp` | Explosion simulation and noise textures |
| `src/gpu.cpp` | Vulkan setup, acceleration structures and motion blur |
| `src/post.cpp` | Denoising, stars, sparks, bloom, flare and color |
| `src/main.cpp` | Options, the frame loop and video encoding |
| `shaders/pathtrace.comp` | The path tracer |
| `shaders/space.glsl` | Planet, sky, fireballs and engine exhaust |
| `shaders/materials.glsl` | Materials |

## Third-party code

- [Open Image Denoise](https://www.openimagedenoise.org/), downloaded separately
- [stb_image_write](https://github.com/nothings/stb), included
- [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers), included

## License

[MIT](LICENSE). The third-party code above keeps its own licenses.
