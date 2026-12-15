# Kinetics • Iria locomotion

The entire application is `animator.apx`. It compiles with the Apodexis CLI profile to a Linux x86-64 executable. The executable uses system glibc (libc and libm); no compiler, Python, Blender, animation service, model weights or donor clips are needed to run it. The source repository does not include the character.

## Run

From the source root run `make animator`, or use the distribution's `bin/animator`. In the separate Iria kit the executable is `./animator` and a clean input is `Iria-Rest.glb`.

```sh
bin/animator inspect --input Iria.glb
bin/animator strip --input Iria.glb --output Iria-Rest.glb
bin/animator author --input Iria-Rest.glb --output Motion.glb
bin/animator validate --input Motion.glb
bin/animator author --clip Walk --tempo 1.12 --arms 0.84 --stride 0.96 --samples 96 --input Iria-Rest.glb --output Brisk.glb
```

`author` replaces **all** animations in the new asset; it never modifies the input. Use a new output name. `--clip` takes `All` (default), `Walk`, `Jog` or `Sprint`. `--tempo` multiplies cadence (0.5 to 2); `--arms` multiplies shoulder excursion (0.5 to 1.25); `--stride` multiplies cycle distance (0.85 to 1.10); `--samples` sets intervals per cycle (48 to 240, default 64). Use `--help` for the compact reference. The tool accepts standard streams instead of named files. Do not redirect a command to its own input path. `inspect` and `validate` emit JSON; GLBs on stdout contain no logging. Diagnostics use stderr and errors return nonzero.

## Motion design

Iria faces +Z, uses +Y up and metre units. `style` holds the editable timing, stance, swing and arm controls. `ankle` rolls the heel onto the sole, then lifts the heel with toe counter-rotation. A nonuniform cubic path returns the boot to heel strike. Each leg uses its own rest lengths and a pole-guided two-bone solve. Both legs constrain hip height. The spine and neck share rotational offsets; the arms swing counter to the legs. Coat, scarf and accessories follow with separate phases, not cloth physics. These are procedural adaptations of the original Skypost gait design, whose timings were informed by earlier reference studies. No external skeleton motion or reference files are sampled at runtime.

`generate` writes the time, translation and quaternion arrays, buffer views, accessors, samplers and channels from scratch. It reuses the first pose at the loop boundary. All default clips have matching channel sets. Read `animation.extras.strideMetres` and `cycleSeconds` to move the character at its authored speed, or drive phase by distance for blends. The animation itself is in place. Tuning the tempo without changing speed will slide the feet.

## Scope and verification

The supported profile is the Iria family: one rooted skin, unique named joints with translation-only rests, the expected hip/spine/limb chains, embedded images and one GLB 2.0 BIN. The 23-joint atelier model uses the common joints only. The 75-joint models also drive toes, wrists, twist joints and clothing. Animation accessors, views and data must occupy a separate aligned suffix. No external resources, required extensions, sparse accessors, compression, generic humanoid retargeting, automatic fitting of arbitrary proportions, or preservation of prior clips. `validate` checks this writer's packed LINEAR layout, targets, timing, metadata, finite keys, normalized and continuous rotations and closed loops. It is not a full glTF validator. The current tool processes the document in memory; raw streams do not imply constant memory. Use known input files, and OS resource controls for untrusted documents.

For Godot 4.7.2, disable tangent generation on these meshes without UVs, disable removal of immutable tracks, and import animations at 120 fps for precise foot placement. Import sampling is independent of display fps. Set loop mode to Linear for all three animations. Skypost also requires its non-locomotion animations, so load the new gait tracks separately instead of overwriting its character. No shipped game asset is changed by this example.

From the source root, run `make test-kinetics`, then `python3 -B tests/verify_locomotion.py bin/animator /absolute/path/to/Iria.glb .local/new-review`. Use a fresh review directory. Import `Locomotion.glb` into a disposable Godot project with the settings above; run `godot --headless --path PROJECT --script /absolute/path/to/tests/locomotion.gd`. This independent playback test samples the default clips including intermediate poses and checks both feet, wrists and ankle motion. It uses approximation points on the soles, not a collision test on every vertex. The scripts are observers only.
